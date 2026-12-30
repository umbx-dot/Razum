#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static void propagate_sub_interfaces(Program *program) {
    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < program->interfaces.count; i++) {
            InterfaceType *src = LIST_AT(program->interfaces, InterfaceType, i);
            for (int s = 0; s < src->sub_interfaces.count; s++) {
                InterfaceType *dst = LIST_AT(src->sub_interfaces, InterfaceType, s);
                for (int k = 0; k < src->implementors.count; k++) {
                    StructType *impl = LIST_AT(src->implementors, StructType, k);
                    bool found = false;
                    for (int d = 0; d < dst->implementors.count; d++) {
                        if (LIST_AT(dst->implementors, StructType, d) == impl) {
                            found = true;
                            break;
                        }
                    }
                    if (!found) {
                        arena_list_push(&dst->implementors, impl);
                        changed = true;
                    }
                }
            }
        }
    }
}

static Statement *make_dispatch_case_body(const Function *stub, const StructType *impl, const char *method_name, int line, int col) {
    Statement *body = new_statement(STATEMENT_BLOCK, line, col);
    size_t clen = strlen(impl->name) + strlen(method_name) + 3;
    char *cname = arena_alloc(clen);
    snprintf(cname, clen, "%s__%s", impl->name, method_name);

    Expression *self_ref = new_expression(EXPRESSION_NAME, line, col);
    self_ref->name.name = "self";
    Expression *data_field = new_expression(EXPRESSION_FIELD, line, col);
    data_field->field.base = self_ref;
    data_field->field.name = "data";
    Shape *impl_ptr = new_shape(TYPE_POINTER, line, col);
    Shape *impl_shape = new_shape(TYPE_STRUCT, line, col);
    impl_shape->struct_name = impl->name;
    impl_ptr->element = impl_shape;
    Expression *cast_self = new_expression(EXPRESSION_CAST, line, col);
    cast_self->cast.target = TYPE_POINTER;
    cast_self->cast.shape = impl_ptr;
    cast_self->cast.operand = data_field;

    Expression *call = new_expression(EXPRESSION_CALL, line, col);
    call->call.name = cname;
    arena_list_push(&call->call.arguments, cast_self);
    int vis = visible_parameter_count(stub);
    for (int p = 1; p < vis; p++) {
        Expression *arg = new_expression(EXPRESSION_NAME, line, col);
        arg->name.name = LIST_AT(stub->parameters, Parameter, p)->name;
        arena_list_push(&call->call.arguments, arg);
    }
    for (int e = 0; e < stub->extra_returns; e++) {
        Expression *out_arg = new_expression(EXPRESSION_NAME, line, col);
        out_arg->name.name = LIST_AT(stub->parameters, Parameter, vis + e)->name;
        arena_list_push(&call->call.arguments, out_arg);
    }
    if (stub->sret_shape != NULL) {
        Expression *sret_arg = new_expression(EXPRESSION_NAME, line, col);
        sret_arg->name.name = LIST_AT(stub->parameters, Parameter, stub->parameters.count - 1)->name;
        arena_list_push(&call->call.arguments, sret_arg);
    }
    if (stub->return_type == TYPE_VOID) {
        Statement *cstmt = new_statement(STATEMENT_CALL, line, col);
        cstmt->call = call;
        arena_list_push(&body->block, cstmt);
        arena_list_push(&body->block, new_statement(STATEMENT_RETURN, line, col));
    } else {
        Statement *ret = new_statement(STATEMENT_RETURN, line, col);
        ret->return_value = call;
        arena_list_push(&body->block, ret);
    }
    return body;
}

static void check_dispatch_fn(void *data) {
    Checker *checker = data;
    check_function(checker, checker->function);
}

void synthesize_interface_dispatches(Program *program) {
    if (program->interfaces.count == 0) {
        return;
    }
    propagate_sub_interfaces(program);
    for (int i = 0; i < program->interfaces.count; i++) {
        InterfaceType *iface = LIST_AT(program->interfaces, InterfaceType, i);
        for (int m = 0; m < iface->methods.count; m++) {
            const InterfaceMethod *im = LIST_AT(iface->methods, InterfaceMethod, m);
            size_t flen = strlen(iface->name) + strlen(im->name) + 3;
            char *fname = arena_alloc(flen);
            snprintf(fname, flen, "%s__%s", iface->name, im->name);
            Function *stub = find_function(program, fname);
            if (stub == NULL || !stub->is_referenced) {
                continue;
            }
            int line = im->line;
            int col = im->column;
            Statement *body = new_statement(STATEMENT_BLOCK, line, col);
            if (iface->implementors.count > 0) {
                Statement *sw = new_statement(STATEMENT_SWITCH, line, col);
                Expression *self_ref = new_expression(EXPRESSION_NAME, line, col);
                self_ref->name.name = "self";
                Expression *tid_field = new_expression(EXPRESSION_FIELD, line, col);
                tid_field->field.base = self_ref;
                tid_field->field.name = "type_id";
                sw->switch_statement.value = tid_field;
                for (int k = 0; k < iface->implementors.count; k++) {
                    const StructType *impl = LIST_AT(iface->implementors, StructType, k);
                    SwitchCase *sc = arena_alloc(sizeof *sc);
                    sc->line = line;
                    sc->column = col;
                    Expression *cv = new_expression(EXPRESSION_INT, line, col);
                    cv->int_literal.value = impl->type_id;
                    cv->int_literal.literal_type = TYPE_LONG;
                    arena_list_push(&sc->values, cv);
                    sc->body = make_dispatch_case_body(stub, impl, im->name, line, col);
                    arena_list_push(&sw->switch_statement.cases, sc);
                }
                arena_list_push(&body->block, sw);
            }
            Expression *pcall = new_expression(EXPRESSION_CALL, line, col);
            pcall->call.name = "panic";
            Expression *pmsg = new_expression(EXPRESSION_STRING, line, col);
            pmsg->string.bytes = "nil interface method call";
            pmsg->string.length = 25;
            arena_list_push(&pcall->call.arguments, pmsg);
            Statement *pstmt = new_statement(STATEMENT_CALL, line, col);
            pstmt->call = pcall;
            arena_list_push(&body->block, pstmt);
            if (stub->return_type != TYPE_VOID) {
                Statement *zret = new_statement(STATEMENT_RETURN, line, col);
                Expression *z = new_expression(EXPRESSION_INT, line, col);
                if (stub->return_type == TYPE_DOUBLE || stub->return_type == TYPE_FLOAT) {
                    z = new_expression(EXPRESSION_DOUBLE, line, col);
                } else if (stub->return_type == TYPE_STRING) {
                    z = new_expression(EXPRESSION_STRING, line, col);
                    z->string.bytes = "";
                } else if (stub->return_type == TYPE_POINTER || stub->return_type == TYPE_FUNCTION) {
                    z->int_literal.literal_type = TYPE_POINTER;
                } else {
                    z->int_literal.literal_type = stub->return_type;
                }
                zret->return_value = z;
                arena_list_push(&body->block, zret);
            } else {
                arena_list_push(&body->block, new_statement(STATEMENT_RETURN, line, col));
            }
            int saved_extra = stub->extra_returns;
            Shape *saved_sret = stub->sret_shape;
            stub->extra_returns = 0;
            stub->sret_shape = NULL;
            stub->body = body;
            stub->body_checked = false;
            Checker sub = {.program = program, .function = stub};
            diagnostic_try(check_dispatch_fn, &sub);
            stub->extra_returns = saved_extra;
            stub->sret_shape = saved_sret;
        }
    }
}
