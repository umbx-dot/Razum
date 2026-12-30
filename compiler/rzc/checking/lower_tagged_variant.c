#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static const EnumType *resolve_tagged_base(Checker *checker, Expression *base) {
    if (base->kind == EXPRESSION_INDEX && base->index.base->kind == EXPRESSION_NAME &&
        base->index.index->kind == EXPRESSION_NAME &&
        scopes_find(&checker->scopes, base->index.base->name.name) == NULL) {
        EnumType *tmpl = find_tagged_enum(checker->program, base->index.base->name.name);
        if (tmpl != NULL && tmpl->is_generic) {
            Shape *gshape = new_shape(TYPE_STRUCT, base->line, base->column);
            gshape->struct_name = tmpl->name;
            Shape *targ = base->index.index->shape != NULL
                ? clone_shape(base->index.index->shape)
                : new_shape(TYPE_STRUCT, base->index.index->line, base->index.index->column);
            if (base->index.index->shape == NULL) {
                targ->struct_name = base->index.index->name.name;
            }
            arena_list_push(&gshape->type_args, targ);
            resolve_shape(checker->program, gshape);
            if (gshape->structure != NULL && gshape->structure->tagged_enum != NULL) {
                return gshape->structure->tagged_enum;
            }
        }
        return NULL;
    }
    if (base->kind != EXPRESSION_NAME) {
        return NULL;
    }
    if (base->shape != NULL && base->shape->kind == TYPE_STRUCT) {
        Shape *s = (Shape *)base->shape;
        resolve_shape(checker->program, s);
        if (s->structure != NULL && s->structure->tagged_enum != NULL) {
            return s->structure->tagged_enum;
        }
        return NULL;
    }
    if (scopes_find(&checker->scopes, base->name.name) != NULL) {
        return NULL;
    }
    EnumType *en = find_tagged_enum(checker->program, base->name.name);
    if (en != NULL && en->is_generic) {
        compile_error(base->line, base->column, "generic enum '%s' requires type arguments, as in %s[T].Variant",
                      en->name, en->name);
    }
    return en;
}

static int find_variant_index(const EnumType *en, const char *vname) {
    for (int i = 0; i < en->members.count; i++) {
        if (strcmp(LIST_AT(en->members, EnumMember, i)->name, vname) == 0) {
            return i;
        }
    }
    return -1;
}

static void emit_tagged_construct(Checker *checker, Expression *expr, const EnumType *en, int vidx, PointerList *args) {
    int line = expr->line;
    int col = expr->column;
    if (checker->hoist_target == NULL || checker->function == NULL) {
        compile_error(line, col, "cannot construct enum '%s' in this context", en->name);
    }
    char buf[32];
    int n = snprintf(buf, sizeof buf, "@tu_%d", checker->temp_counter++);
    const char *tmp = arena_copy_text(buf, (size_t)n);
    Shape *eshape = new_shape(TYPE_STRUCT, line, col);
    eshape->struct_name = en->name;
    eshape->structure = en->record;
    Symbol *sym = scopes_declare(&checker->scopes, tmp, eshape, SYMBOL_LOCAL, line, col, 0);
    sym->is_multi_return = true;
    Statement *decl = new_statement(STATEMENT_DECLARATION, line, col);
    decl->declaration.name = tmp;
    decl->declaration.shape = eshape;
    decl->declaration.type = TYPE_STRUCT;
    decl->declaration.symbol = sym;
    arena_list_push(checker->hoist_target, decl);

    Expression *ref0 = new_expression(EXPRESSION_NAME, line, col);
    ref0->name.name = tmp;
    Expression *tag_fld = new_expression(EXPRESSION_FIELD, line, col);
    tag_fld->field.base = ref0;
    tag_fld->field.name = "@tag";
    Expression *tag_val = new_expression(EXPRESSION_INT, line, col);
    tag_val->int_literal.value = vidx;
    tag_val->int_literal.literal_type = TYPE_INT;
    Statement *set_tag = new_statement(STATEMENT_ASSIGNMENT, line, col);
    set_tag->assignment.target = tag_fld;
    set_tag->assignment.operator = OP_ASSIGN;
    set_tag->assignment.value = tag_val;
    check_statement(checker, set_tag);
    arena_list_push(checker->hoist_target, set_tag);

    if (args != NULL) {
        for (int j = 0; j < args->count; j++) {
            char fbuf[32];
            snprintf(fbuf, sizeof fbuf, "_v%d_%d", vidx, j);
            Expression *ref = new_expression(EXPRESSION_NAME, line, col);
            ref->name.name = tmp;
            Expression *fld = new_expression(EXPRESSION_FIELD, line, col);
            fld->field.base = ref;
            fld->field.name = arena_copy_text(fbuf, strlen(fbuf));
            Statement *set_f = new_statement(STATEMENT_ASSIGNMENT, line, col);
            set_f->assignment.target = fld;
            set_f->assignment.operator = OP_ASSIGN;
            set_f->assignment.value = LIST_AT(*args, Expression, j);
            check_statement(checker, set_f);
            arena_list_push(checker->hoist_target, set_f);
        }
    }
    memset(expr, 0, sizeof *expr);
    expr->kind = EXPRESSION_NAME;
    expr->line = line;
    expr->column = col;
    expr->type = TYPE_STRUCT;
    expr->shape = eshape;
    expr->name.name = tmp;
    expr->name.symbol = sym;
}

bool try_check_tagged_unit_variant(Checker *checker, Expression *expression) {
    const EnumType *en = resolve_tagged_base(checker, expression->field.base);
    if (en == NULL) {
        return false;
    }
    int vidx = find_variant_index(en, expression->field.name);
    if (vidx < 0) {
        compile_error(expression->line, expression->column, "enum '%s' has no variant '%s'", en->name, expression->field.name);
    }
    const EnumMember *m = LIST_AT(en->members, EnumMember, vidx);
    if (m->payload_shapes.count > 0) {
        compile_error(expression->line, expression->column, "variant '%s.%s' requires %d argument(s)",
                      en->name, m->name, m->payload_shapes.count);
    }
    emit_tagged_construct(checker, expression, en, vidx, NULL);
    return true;
}

bool try_check_tagged_variant_call(Checker *checker, Expression *call) {
    if (call->call.callee == NULL || call->call.callee->kind != EXPRESSION_FIELD) {
        return false;
    }
    const EnumType *en = resolve_tagged_base(checker, call->call.callee->field.base);
    if (en == NULL) {
        return false;
    }
    const char *vname = call->call.callee->field.name;
    int vidx = find_variant_index(en, vname);
    if (vidx < 0) {
        compile_error(call->line, call->column, "enum '%s' has no variant '%s'", en->name, vname);
    }
    const EnumMember *m = LIST_AT(en->members, EnumMember, vidx);
    if (call->call.arguments.count != m->payload_shapes.count) {
        compile_error(call->line, call->column, "variant '%s.%s' takes %d argument(s), not %d",
                      en->name, m->name, m->payload_shapes.count, call->call.arguments.count);
    }
    emit_tagged_construct(checker, call, en, vidx, &call->call.arguments);
    return true;
}
