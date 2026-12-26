#include "checking/check_nil_internal.h"

void check_nil_expr(const NilContext *ctx, NilFlow flow, const Expression *expr) {
    if (expr == NULL || !flow.reachable) {
        return;
    }
    switch (expr->kind) {
        case EXPRESSION_DEREF:
            check_nil_expr(ctx, flow, expr->unary.operand);
            check_nil_require_non_nil(ctx, flow, expr->unary.operand, "dereference");
            return;
        case EXPRESSION_FIELD:
            check_nil_expr(ctx, flow, expr->field.base);
            if (expr->field.base->type == TYPE_POINTER) {
                check_nil_require_non_nil(ctx, flow, expr->field.base, "access a field through");
            }
            return;
        case EXPRESSION_INDEX:
            check_nil_expr(ctx, flow, expr->index.base);
            check_nil_expr(ctx, flow, expr->index.index);
            if (expr->index.base->type == TYPE_POINTER) {
                check_nil_require_non_nil(ctx, flow, expr->index.base, "index");
            }
            return;
        case EXPRESSION_BINARY:
            if (expr->binary.operator == OP_AND) {
                check_nil_expr(ctx, flow, expr->binary.left);
                NilFlow t = check_nil_copy_flow(ctx, flow);
                NilFlow f = check_nil_copy_flow(ctx, flow);
                check_nil_refine_condition(ctx, expr->binary.left, &t, &f);
                check_nil_expr(ctx, t, expr->binary.right);
                return;
            }
            if (expr->binary.operator == OP_OR) {
                check_nil_expr(ctx, flow, expr->binary.left);
                NilFlow t = check_nil_copy_flow(ctx, flow);
                NilFlow f = check_nil_copy_flow(ctx, flow);
                check_nil_refine_condition(ctx, expr->binary.left, &t, &f);
                check_nil_expr(ctx, f, expr->binary.right);
                return;
            }
            check_nil_expr(ctx, flow, expr->binary.left);
            check_nil_expr(ctx, flow, expr->binary.right);
            return;
        case EXPRESSION_CONDITIONAL: {
            check_nil_expr(ctx, flow, expr->conditional.condition);
            NilFlow t = check_nil_copy_flow(ctx, flow);
            NilFlow f = check_nil_copy_flow(ctx, flow);
            check_nil_refine_condition(ctx, expr->conditional.condition, &t, &f);
            check_nil_expr(ctx, t, expr->conditional.when_true);
            check_nil_expr(ctx, f, expr->conditional.when_false);
            return;
        }
        case EXPRESSION_CALL: {
            check_nil_expr(ctx, flow, expr->call.callee);
            const Function *callee = expr->call.target;
            for (int i = 0; i < expr->call.arguments.count; i++) {
                const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
                check_nil_expr(ctx, flow, arg);
                if (callee != NULL && i < callee->parameters.count) {
                    const Shape *param = LIST_AT(callee->parameters, Parameter, i)->shape;
                    if (param != NULL && param->kind == TYPE_POINTER && !param->nullable) {
                        check_nil_require_non_nil(ctx, flow, arg, "pass");
                    }
                }
            }
            return;
        }
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
            check_nil_expr(ctx, flow, expr->unary.operand);
            return;
        case EXPRESSION_CAST:
            check_nil_expr(ctx, flow, expr->cast.operand);
            return;
        case EXPRESSION_NEW:
            check_nil_expr(ctx, flow, expr->allocation.count);
            return;
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                check_nil_expr(ctx, flow, LIST_AT(expr->list, Expression, i));
            }
            return;
        default:
            return;
    }
}
