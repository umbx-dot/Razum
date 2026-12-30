#include "analysis/inline_internal.h"

#include "common/arena.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static void pin_shape(const Shape *shape) {
    if (shape == NULL) { return; }
    if (shape->kind == TYPE_STRUCT && shape->structure != NULL && !shape->structure->layout_pinned) {
        shape->structure->layout_pinned = true;
        for (int i = 0; i < shape->structure->fields.count; i++) {
            pin_shape(LIST_AT(shape->structure->fields, Field, i)->shape);
        }
    } else if (shape->kind == TYPE_FUNCTION) {
        pin_shape(shape->result);
        for (int i = 0; i < shape->parameters.count; i++) { pin_shape(LIST_AT(shape->parameters, Shape, i)); }
    } else if (shape->element != NULL) {
        pin_shape(shape->element);
    }
}

static void scan_expr_pins(const Expression *e) {
    if (e == NULL) { return; }
    switch (e->kind) {
        case EXPRESSION_CAST:
            pin_shape(e->shape);
            pin_shape(e->cast.shape);
            if (e->cast.operand != NULL) {
                pin_shape(e->cast.operand->shape);
                scan_expr_pins(e->cast.operand);
            }
            return;
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS: scan_expr_pins(e->unary.operand); return;
        case EXPRESSION_BINARY: scan_expr_pins(e->binary.left); scan_expr_pins(e->binary.right); return;
        case EXPRESSION_INDEX: scan_expr_pins(e->index.base); scan_expr_pins(e->index.index); return;
        case EXPRESSION_FIELD: scan_expr_pins(e->field.base); return;
        case EXPRESSION_CONDITIONAL:
            scan_expr_pins(e->conditional.condition);
            scan_expr_pins(e->conditional.when_true);
            scan_expr_pins(e->conditional.when_false);
            return;
        case EXPRESSION_NEW: scan_expr_pins(e->allocation.count); return;
        case EXPRESSION_LIST:
            for (int i = 0; i < e->list.count; i++) { scan_expr_pins(LIST_AT(e->list, Expression, i)); }
            return;
        case EXPRESSION_CALL:
            scan_expr_pins(e->call.callee);
            if (e->call.target == NULL || e->call.target->extern_dll != NULL || e->call.target->is_library) {
                for (int i = 0; i < e->call.arguments.count; i++) {
                    const Expression *arg = LIST_AT(e->call.arguments, Expression, i);
                    if (arg != NULL && arg->shape != NULL && (arg->shape->kind == TYPE_POINTER || arg->shape->kind == TYPE_STRUCT)) {
                        pin_shape(arg->shape);
                    }
                }
            }
            for (int i = 0; i < e->call.arguments.count; i++) { scan_expr_pins(LIST_AT(e->call.arguments, Expression, i)); }
            return;
        default: return;
    }
}

static void scan_stmt_pins(const Statement *s) {
    if (s == NULL) { return; }
    switch (s->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < s->block.count; i++) { scan_stmt_pins(LIST_AT(s->block, Statement, i)); }
            return;
        case STATEMENT_DECLARATION: scan_expr_pins(s->declaration.initial); return;
        case STATEMENT_ASSIGNMENT: scan_expr_pins(s->assignment.target); scan_expr_pins(s->assignment.value); return;
        case STATEMENT_INCREMENT: scan_expr_pins(s->increment.target); return;
        case STATEMENT_IF:
            scan_expr_pins(s->if_statement.condition);
            scan_stmt_pins(s->if_statement.then_branch);
            scan_stmt_pins(s->if_statement.else_branch);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO: scan_expr_pins(s->while_statement.condition); scan_stmt_pins(s->while_statement.body); return;
        case STATEMENT_FOR:
            scan_stmt_pins(s->for_statement.initial);
            scan_expr_pins(s->for_statement.condition);
            scan_stmt_pins(s->for_statement.step);
            scan_stmt_pins(s->for_statement.body);
            return;
        case STATEMENT_SWITCH:
            scan_expr_pins(s->switch_statement.value);
            for (int i = 0; i < s->switch_statement.cases.count; i++) {
                scan_stmt_pins(LIST_AT(s->switch_statement.cases, SwitchCase, i)->body);
            }
            return;
        case STATEMENT_RETURN: scan_expr_pins(s->return_value); return;
        case STATEMENT_CALL: scan_expr_pins(s->call); return;
        case STATEMENT_GO: scan_expr_pins(s->go_statement.call); scan_stmt_pins(s->go_statement.body); return;
        default: return;
    }
}

static bool repack_one(StructType *st) {
    int n = st->fields.count;
    if (n <= 1) { return false; }
#ifdef RAZUM_NATIVE_FRONTEND
    int32_t *sizes = arena_alloc((size_t)n * sizeof *sizes);
    int32_t *aligns = arena_alloc((size_t)n * sizeof *aligns);
    int32_t *order = arena_alloc((size_t)n * sizeof *order);
    int32_t *offsets = arena_alloc((size_t)n * sizeof *offsets);
    for (int i = 0; i < n; i++) {
        const Field *f = LIST_AT(st->fields, Field, i);
        sizes[i] = shape_size(f->shape);
        aligns[i] = shape_alignment(f->shape);
    }
    NativeStructPackRequest req = {
        .count = n, .old_size = st->size,
        .field_sizes = sizes, .field_aligns = aligns,
        .order = order, .out_offsets = offsets,
    };
    if (rzc_pack_struct_fields(&req) == 0) { return false; }
    for (int i = 0; i < n; i++) { LIST_AT(st->fields, Field, i)->offset = offsets[i]; }
    st->size = req.out_new_size;
    st->alignment = req.out_max_align;
    return true;
#else
    int *order = arena_alloc((size_t)n * sizeof *order);
    for (int i = 0; i < n; i++) { order[i] = i; }
    for (int i = 1; i < n; i++) {
        int key = order[i];
        int key_align = shape_alignment(LIST_AT(st->fields, Field, key)->shape);
        int j = i - 1;
        while (j >= 0 && shape_alignment(LIST_AT(st->fields, Field, order[j])->shape) < key_align) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = key;
    }
    int *offsets = arena_alloc((size_t)n * sizeof *offsets);
    int offset = 0, max_align = 1;
    for (int i = 0; i < n; i++) {
        const Field *f = LIST_AT(st->fields, Field, order[i]);
        int align = shape_alignment(f->shape);
        int fsize = shape_size(f->shape);
        if (align > max_align) { max_align = align; }
        offset = (offset + align - 1) & -align;
        offsets[order[i]] = offset;
        offset += fsize;
    }
    int new_size = (offset + max_align - 1) & -max_align;
    if (new_size >= st->size) { return false; }
    for (int i = 0; i < n; i++) { LIST_AT(st->fields, Field, i)->offset = offsets[i]; }
    st->size = new_size;
    st->alignment = max_align;
    return true;
#endif
}

static void refresh_symbol_size(Symbol *sym) {
    if (sym == NULL || sym->shape == NULL || sym->is_reference || managed_array(sym->shape)) { return; }
    if (is_aggregate(sym->shape->kind)) { sym->size = (shape_size(sym->shape) + 7) / 8 * 8; }
}

void pack_internal_structs(Program *program) {
    if (program == NULL || !program->optimize || program->structs.count == 0) { return; }
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if (!fn->is_library && fn->body != NULL && contains_asm(fn->body)) { return; }
        if (fn->is_exported || fn->extern_dll != NULL || fn->is_library) {
            pin_shape(fn->return_shape);
            for (int p = 0; p < fn->parameters.count; p++) { pin_shape(LIST_AT(fn->parameters, Parameter, p)->shape); }
        }
        if (fn->body_checked && fn->body != NULL) { scan_stmt_pins(fn->body); }
    }
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (g->is_exported || g->is_library) { pin_shape(g->shape); }
        scan_expr_pins(g->initial);
    }
    for (int i = 0; i < program->structs.count; i++) {
        StructType *st = LIST_AT(program->structs, StructType, i);
        if (st->is_library || st->layout_pinned) { pin_shape(&(Shape){.kind = TYPE_STRUCT, .structure = st}); }
    }
    bool any_changed = false;
    for (int pass = 0; pass < program->structs.count; pass++) {
        bool changed = false;
        for (int i = 0; i < program->structs.count; i++) {
            StructType *st = LIST_AT(program->structs, StructType, i);
            if (!st->is_library && !st->layout_pinned && st->layout == LAYOUT_DONE && repack_one(st)) {
                changed = true;
                any_changed = true;
            }
        }
        if (!changed) { break; }
    }
    if (!any_changed) { return; }
    for (int i = 0; i < program->globals.count; i++) { refresh_symbol_size(LIST_AT(program->globals, GlobalVariable, i)->symbol); }
    for (int i = 0; i < program->functions.count; i++) {
        Function *fn = LIST_AT(program->functions, Function, i);
        for (int k = 0; k < fn->locals.count; k++) { refresh_symbol_size(LIST_AT(fn->locals, Symbol, k)); }
        for (int k = 0; k < fn->parameters.count; k++) { refresh_symbol_size(LIST_AT(fn->parameters, Parameter, k)->symbol); }
    }
}
