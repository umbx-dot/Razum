#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static Expression *make_name(const char *name, int line, int col) {
    Expression *e = new_expression(EXPRESSION_NAME, line, col);
    e->name.name = name;
    return e;
}

static Expression *make_zero_expr(Checker *checker, const Shape *shape, int line, int col, PointerList *hoist) {
    if (shape->enumeration != NULL) {
        Expression *z = new_expression(EXPRESSION_INT, line, col);
        Expression *cast = new_expression(EXPRESSION_CAST, line, col);
        cast->cast.shape = clone_shape(shape);
        cast->cast.target = shape->kind;
        cast->cast.operand = z;
        return cast;
    }
    if (is_integer(shape->kind) || shape->kind == TYPE_BOOL) {
        Expression *z = new_expression(EXPRESSION_INT, line, col);
        z->int_literal.literal_type = shape->kind;
        return z;
    }
    if (shape->kind == TYPE_FLOAT || shape->kind == TYPE_DOUBLE) {
        Expression *d = new_expression(EXPRESSION_DOUBLE, line, col);
        if (shape->kind == TYPE_DOUBLE) {
            return d;
        }
        Expression *cast = new_expression(EXPRESSION_CAST, line, col);
        cast->cast.shape = clone_shape(shape);
        cast->cast.target = TYPE_FLOAT;
        cast->cast.operand = d;
        return cast;
    }
    if (shape->kind == TYPE_STRING) {
        Expression *s = new_expression(EXPRESSION_STRING, line, col);
        s->string.bytes = "";
        return s;
    }
    if (shape->kind == TYPE_POINTER || shape->kind == TYPE_FUNCTION) {
        Expression *p = new_expression(EXPRESSION_INT, line, col);
        p->int_literal.literal_type = TYPE_POINTER;
        return p;
    }
    char buf[32];
    snprintf(buf, sizeof buf, "@try_z_%d", checker->temp_counter++);
    const char *zname = arena_copy_text(buf, strlen(buf));
    Statement *zdecl = new_statement(STATEMENT_DECLARATION, line, col);
    zdecl->declaration.name = zname;
    zdecl->declaration.shape = clone_shape(shape);
    zdecl->declaration.type = shape->kind;
    check_statement(checker, zdecl);
    arena_list_push(hoist, zdecl);
    return make_name(zname, line, col);
}

static Statement *emit_err_return(Checker *checker, const char *err_name, int line, int col, PointerList *hoist) {
    Function *fn = checker->function;
    Expression *nil_expr = new_expression(EXPRESSION_INT, line, col);
    nil_expr->int_literal.literal_type = TYPE_POINTER;
    Expression *cond = new_expression(EXPRESSION_BINARY, line, col);
    cond->binary.operator = OP_NOT_EQUAL;
    cond->binary.left = make_name(err_name, line, col);
    cond->binary.right = nil_expr;

    Statement *body = new_statement(STATEMENT_BLOCK, line, col);
    if (fn->extra_returns == 0) {
        Statement *ret = new_statement(STATEMENT_RETURN, line, col);
        ret->return_value = make_name(err_name, line, col);
        arena_list_push(&body->block, ret);
    } else {
        int base_param = visible_parameter_count(fn);
        for (int i = 0; i < fn->extra_returns; i++) {
            const Parameter *param = LIST_AT(fn->parameters, Parameter, base_param + i);
            Expression *deref = new_expression(EXPRESSION_DEREF, line, col);
            deref->unary.operand = make_name(param->name, line, col);
            Statement *store = new_statement(STATEMENT_ASSIGNMENT, line, col);
            store->assignment.target = deref;
            store->assignment.operator = OP_ASSIGN;
            store->assignment.value = i == fn->extra_returns - 1
                ? make_name(err_name, line, col)
                : make_zero_expr(checker, param->shape->element, line, col, hoist);
            arena_list_push(&body->block, store);
        }
        if (fn->sret_shape != NULL) {
            const Parameter *sp = LIST_AT(fn->parameters, Parameter, fn->parameters.count - 1);
            Expression *deref = new_expression(EXPRESSION_DEREF, line, col);
            deref->unary.operand = make_name(sp->name, line, col);
            Statement *store = new_statement(STATEMENT_ASSIGNMENT, line, col);
            store->assignment.target = deref;
            store->assignment.operator = OP_ASSIGN;
            store->assignment.value = make_zero_expr(checker, fn->sret_shape, line, col, hoist);
            arena_list_push(&body->block, store);
            Statement *ret = new_statement(STATEMENT_RETURN, line, col);
            arena_list_push(&body->block, ret);
        } else {
            Statement *ret = new_statement(STATEMENT_RETURN, line, col);
            ret->return_value = make_zero_expr(checker, fn->return_shape, line, col, hoist);
            arena_list_push(&body->block, ret);
        }
    }
    Statement *guard = new_statement(STATEMENT_IF, line, col);
    guard->if_statement.condition = cond;
    guard->if_statement.then_branch = body;
    return guard;
}

static const char *hoist_decl(Checker *checker, const char *prefix, const Shape *shape,
                              Expression *initial, int line, int col, PointerList *hoist) {
    char buf[32];
    snprintf(buf, sizeof buf, "%s_%d", prefix, checker->temp_counter++);
    const char *name = arena_copy_text(buf, strlen(buf));
    Statement *decl = new_statement(STATEMENT_DECLARATION, line, col);
    decl->declaration.name = name;
    decl->declaration.shape = clone_shape(shape);
    decl->declaration.type = shape->kind;
    decl->declaration.initial = initial;
    check_statement(checker, decl);
    arena_list_push(hoist, decl);
    return name;
}

ValueType check_try(Checker *checker, Expression *expression) {
    Function *fn = checker->function;
    int line = expression->line;
    int col = expression->column;
    if (fn == NULL) {
        compile_error(line, col, "'?' can only be used inside a function");
    }
    const Shape *last_ret = fn->extra_returns == 0
        ? fn->return_shape
        : LIST_AT(fn->parameters, Parameter, visible_parameter_count(fn) + fn->extra_returns - 1)->shape->element;
    if (last_ret == NULL || last_ret->kind != TYPE_STRING) {
        compile_error(line, col, "'?' requires enclosing function '%s' to return error or (..., error)", fn->name);
    }
    if (checker->hoist_target == NULL) {
        compile_error(line, col, "'?' cannot be used in this expression context");
    }
    PointerList *hoist = checker->hoist_target;
    Expression *operand = expression->unary.operand;

    Function *multi_target = NULL;
    if (operand->kind == EXPRESSION_CALL) {
        if (operand->call.callee != NULL && !rewrite_package_call(checker, operand)) {
            rewrite_struct_method(checker, operand);
        }
        if (operand->call.callee == NULL && operand->call.name != NULL) {
            Function *cand = find_function(checker->program, operand->call.name);
            if (cand != NULL && cand->is_generic) {
                cand = specialize_generic_function(checker, cand, operand);
                operand->call.name = cand->name;
            }
            if (cand != NULL && cand->extra_returns > 0) {
                if (cand->result == RESULT_PENDING || cand->result == RESULT_INFERRED_BODY) {
                    infer_function_result(checker->program, cand, operand->line, operand->column);
                }
                multi_target = cand;
            }
        }
    }

    const char *result_name;
    const char *err_name;
    if (multi_target != NULL) {
        if (multi_target->extra_returns != 1) {
            compile_error(line, col, "'?' supports functions returning error or (T, error), not %d values",
                          multi_target->extra_returns + 1);
        }
        const Parameter *ep = LIST_AT(multi_target->parameters, Parameter, visible_parameter_count(multi_target) + multi_target->extra_returns - 1);
        if (ep->shape->element->kind != TYPE_STRING) {
            compile_error(line, col, "'?' requires the last return value of '%s' to be error", multi_target->name);
        }
        err_name = hoist_decl(checker, "@try_err", ep->shape->element, NULL, line, col, hoist);
        Expression *err_addr = new_expression(EXPRESSION_ADDRESS, line, col);
        err_addr->unary.operand = make_name(err_name, line, col);
        err_addr->is_multi_out_arg = true;
        arena_list_push(&operand->call.arguments, err_addr);
        const Shape *first_ret = multi_target->sret_shape != NULL ? multi_target->sret_shape : multi_target->return_shape;
        result_name = hoist_decl(checker, "@try_val", first_ret, operand, line, col, hoist);
    } else {
        ValueType op_type = check_expression(checker, operand);
        if (op_type != TYPE_STRING) {
            compile_error(line, col, "'?' expects an error expression, not %s", type_with_article(op_type));
        }
        const Shape *es = operand->shape != NULL ? operand->shape : new_shape(TYPE_STRING, line, col);
        err_name = hoist_decl(checker, "@try_err", es, operand, line, col, hoist);
        result_name = err_name;
    }

    Statement *guard = emit_err_return(checker, err_name, line, col, hoist);
    check_statement(checker, guard);
    arena_list_push(hoist, guard);

    memset(expression, 0, sizeof *expression);
    expression->kind = EXPRESSION_NAME;
    expression->line = line;
    expression->column = col;
    expression->name.name = result_name;
    return check_any_expression(checker, expression);
}
