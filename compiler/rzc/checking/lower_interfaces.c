#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static bool shapes_match_iface(const Shape *a, const Shape *b) {
    if (a == NULL || b == NULL) { return a == b; }
    if (a->kind == TYPE_ARRAY && b->kind == TYPE_ARRAY) { return same_shape(a->element, b->element); }
    return same_shape(a, b);
}

static bool method_signatures_match(const Function *iface_fn, const Function *impl_fn) {
    int ivis = visible_parameter_count(iface_fn);
    int cvis = visible_parameter_count(impl_fn);
    if (ivis != cvis || iface_fn->extra_returns != impl_fn->extra_returns) { return false; }
    for (int i = 1; i < ivis; i++) {
        if (!shapes_match_iface(LIST_AT(iface_fn->parameters, Parameter, i)->shape,
                                LIST_AT(impl_fn->parameters, Parameter, i)->shape)) { return false; }
    }
    const Shape *iret = iface_fn->sret_shape != NULL ? iface_fn->sret_shape : iface_fn->return_shape;
    const Shape *cret = impl_fn->sret_shape != NULL ? impl_fn->sret_shape : impl_fn->return_shape;
    if (!shapes_match_iface(iret, cret)) { return false; }
    for (int i = 0; i < iface_fn->extra_returns; i++) {
        if (!shapes_match_iface(LIST_AT(iface_fn->parameters, Parameter, ivis + i)->shape->element,
                                LIST_AT(impl_fn->parameters, Parameter, cvis + i)->shape->element)) { return false; }
    }
    return true;
}

static char *mangle_method_name(const char *owner, const char *method) {
    size_t len = strlen(owner) + strlen(method) + 3;
    char *out = arena_alloc(len);
    snprintf(out, len, "%s__%s", owner, method);
    return out;
}

static void register_implementor(Program *program, InterfaceType *iface, StructType *concrete, int line, int col) {
    for (int i = 0; i < iface->implementors.count; i++) {
        if (LIST_AT(iface->implementors, StructType, i) == concrete) { return; }
    }
    for (int m = 0; m < iface->methods.count; m++) {
        const InterfaceMethod *im = LIST_AT(iface->methods, InterfaceMethod, m);
        Function *iface_fn = find_function(program, mangle_method_name(iface->name, im->name));
        Function *impl_fn = find_function(program, mangle_method_name(concrete->name, im->name));
        if (impl_fn == NULL) {
            compile_error(line, col, "type '%s' does not implement interface '%s': missing method '%s'",
                          concrete->name, iface->name, im->name);
        }
        if (iface_fn != NULL && !method_signatures_match(iface_fn, impl_fn)) {
            compile_error(line, col, "type '%s' does not implement interface '%s': method '%s' has a different signature",
                          concrete->name, iface->name, im->name);
        }
        impl_fn->is_referenced = true;
        enqueue_library_check(program, impl_fn);
    }
    if (concrete->type_id == 0) {
        concrete->type_id = ++program->next_type_id;
    }
    arena_list_push(&iface->implementors, concrete);
}

static void emit_boxed_local(Checker *checker, const Shape *target, Expression *value, Expression *data_expr, Expression *tid_expr) {
    int line = value->line;
    int col = value->column;
    if (checker->hoist_target == NULL || checker->function == NULL) {
        compile_error(line, col, "cannot convert value to interface '%s' in this context", target->structure->name);
    }
    char buf[32];
    int n = snprintf(buf, sizeof buf, "@ibox_%d", checker->temp_counter++);
    const char *tmp = arena_copy_text(buf, (size_t)n);
    Shape *ishape = clone_shape(target);
    Expression *lit = new_expression(EXPRESSION_LIST, line, col);
    lit->shape = ishape;
    lit->type = TYPE_STRUCT;
    arena_list_push(&lit->list, data_expr);
    arena_list_push(&lit->list, tid_expr);
    Symbol *sym = scopes_declare(&checker->scopes, tmp, ishape, SYMBOL_LOCAL, line, col, 0);
    sym->is_multi_return = true;
    Statement *decl = new_statement(STATEMENT_DECLARATION, line, col);
    decl->declaration.name = tmp;
    decl->declaration.shape = ishape;
    decl->declaration.type = TYPE_STRUCT;
    decl->declaration.initial = lit;
    decl->declaration.symbol = sym;
    arena_list_push(checker->hoist_target, decl);

    memset(value, 0, sizeof *value);
    value->kind = EXPRESSION_NAME;
    value->line = line;
    value->column = col;
    value->type = TYPE_STRUCT;
    value->shape = ishape;
    value->name.name = tmp;
    value->name.symbol = sym;
}

static bool box_sub_interface(Checker *checker, const Shape *target, InterfaceType *dst, Expression *value, Shape *byte_ptr) {
    InterfaceType *src = (InterfaceType *)value->shape->structure->interface_type;
    int line = value->line;
    int col = value->column;
    for (int m = 0; m < dst->methods.count; m++) {
        const InterfaceMethod *dm = LIST_AT(dst->methods, InterfaceMethod, m);
        Function *dfn = find_function(checker->program, mangle_method_name(dst->name, dm->name));
        Function *sfn = find_function(checker->program, mangle_method_name(src->name, dm->name));
        if (sfn == NULL || (dfn != NULL && !method_signatures_match(dfn, sfn))) {
            compile_error(line, col, "interface '%s' does not implement '%s': missing or mismatched method '%s'",
                          src->name, dst->name, dm->name);
        }
    }
    bool known = false;
    for (int i = 0; i < src->sub_interfaces.count; i++) {
        if (LIST_AT(src->sub_interfaces, InterfaceType, i) == dst) { known = true; break; }
    }
    if (!known) { arena_list_push(&src->sub_interfaces, dst); }
    Expression *c1 = new_expression(value->kind, line, col);
    *c1 = *value;
    Expression *c2 = new_expression(value->kind, line, col);
    *c2 = *value;
    Expression *fdata = new_expression(EXPRESSION_FIELD, line, col);
    fdata->field.base = c1;
    fdata->field.name = "data";
    fdata->field.field = LIST_AT(src->record->fields, Field, 0);
    fdata->type = TYPE_POINTER;
    fdata->shape = byte_ptr;
    Expression *ftid = new_expression(EXPRESSION_FIELD, line, col);
    ftid->field.base = c2;
    ftid->field.name = "type_id";
    ftid->field.field = LIST_AT(src->record->fields, Field, 1);
    ftid->type = TYPE_LONG;
    ftid->shape = new_shape(TYPE_LONG, line, col);
    emit_boxed_local(checker, target, value, fdata, ftid);
    return true;
}

bool try_box_interface(Checker *checker, const Shape *target, Expression *value) {
    if (!is_interface_shape(target)) { return false; }
    InterfaceType *dst = (InterfaceType *)target->structure->interface_type;
    int line = value->line;
    int col = value->column;
    Shape *byte_ptr = new_shape(TYPE_POINTER, line, col);
    byte_ptr->element = new_shape(TYPE_BYTE, line, col);
    if (value->type == TYPE_POINTER && value->shape == NULL) {
        Expression *nil_data = new_expression(EXPRESSION_INT, line, col);
        nil_data->int_literal.literal_type = TYPE_POINTER;
        nil_data->type = TYPE_POINTER;
        Expression *zero_id = new_expression(EXPRESSION_INT, line, col);
        zero_id->int_literal.literal_type = TYPE_LONG;
        zero_id->type = TYPE_LONG;
        emit_boxed_local(checker, target, value, nil_data, zero_id);
        return true;
    }
    if (is_interface_shape(value->shape)) {
        if (value->shape->structure == target->structure) { return false; }
        return box_sub_interface(checker, target, dst, value, byte_ptr);
    }
    StructType *concrete = NULL;
    bool is_ptr = false;
    if (value->type == TYPE_POINTER && value->shape != NULL && value->shape->element != NULL &&
        value->shape->element->kind == TYPE_STRUCT && value->shape->element->structure != NULL &&
        value->shape->element->structure->interface_type == NULL) {
        concrete = value->shape->element->structure;
        is_ptr = true;
    } else if (value->type == TYPE_STRUCT && value->shape != NULL && value->shape->structure != NULL &&
               value->shape->structure->interface_type == NULL) {
        concrete = value->shape->structure;
    }
    if (concrete == NULL) { return false; }
    register_implementor(checker->program, dst, concrete, line, col);
    Expression *val_copy = new_expression(value->kind, line, col);
    *val_copy = *value;
    Expression *ptr_expr = val_copy;
    if (!is_ptr) {
        Shape *cptr = new_shape(TYPE_POINTER, line, col);
        cptr->element = value->shape;
        Expression *addr = new_expression(EXPRESSION_ADDRESS, line, col);
        addr->unary.operand = val_copy;
        addr->type = TYPE_POINTER;
        addr->shape = cptr;
        if (val_copy->kind == EXPRESSION_NAME && val_copy->name.symbol != NULL) {
            val_copy->name.symbol->address_taken = true;
        }
        ptr_expr = addr;
    }
    Expression *cast_ptr = new_expression(EXPRESSION_CAST, line, col);
    cast_ptr->cast.target = TYPE_POINTER;
    cast_ptr->cast.shape = byte_ptr;
    cast_ptr->cast.operand = ptr_expr;
    cast_ptr->type = TYPE_POINTER;
    cast_ptr->shape = byte_ptr;
    Expression *tid = new_expression(EXPRESSION_INT, line, col);
    tid->int_literal.value = concrete->type_id;
    tid->int_literal.literal_type = TYPE_LONG;
    tid->type = TYPE_LONG;
    emit_boxed_local(checker, target, value, cast_ptr, tid);
    return true;
}
