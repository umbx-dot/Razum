#include "codegen/elf64/ppc64/ppc_internal.h"

static int32_t ppc_scan_expr_sret(const Expression *expr) {
    if (expr == NULL) {
        return 0;
    }
    int32_t total = 0;
    switch (expr->kind) {
        case EXPRESSION_CALL:
            for (int i = 0; i < expr->call.arguments.count; i++) {
                total += ppc_scan_expr_sret(LIST_AT(expr->call.arguments, Expression, i));
            }
            total += ppc_scan_expr_sret(expr->call.callee);
            if (ppc_is_sret(expr->shape)) {
                int32_t sz = shape_size(expr->shape);
                total += ppc_align16(sz < 16 ? 16 : sz);
            }
            return total;
        case EXPRESSION_BINARY:
            return ppc_scan_expr_sret(expr->binary.left) + ppc_scan_expr_sret(expr->binary.right);
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
        case EXPRESSION_DEREF:
            return ppc_scan_expr_sret(expr->unary.operand);
        case EXPRESSION_CAST:
            return ppc_scan_expr_sret(expr->cast.operand);
        case EXPRESSION_FIELD:
            return ppc_scan_expr_sret(expr->field.base);
        case EXPRESSION_INDEX:
            return ppc_scan_expr_sret(expr->index.base) + ppc_scan_expr_sret(expr->index.index);
        case EXPRESSION_CONDITIONAL: {
            int32_t a = ppc_scan_expr_sret(expr->conditional.when_true);
            int32_t b = ppc_scan_expr_sret(expr->conditional.when_false);
            return ppc_scan_expr_sret(expr->conditional.condition) + (a > b ? a : b);
        }
        case EXPRESSION_NEW:
            return ppc_scan_expr_sret(expr->allocation.count);
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                total += ppc_scan_expr_sret(LIST_AT(expr->list, Expression, i));
            }
            if (expr->shape != NULL && (expr->shape->kind != TYPE_ARRAY || expr->shape->count >= 0)) {
                int32_t sz = shape_size(expr->shape);
                total += ppc_align16(sz < 16 ? 16 : sz);
            }
            return total;
        default:
            return 0;
    }
}

int32_t ppc_scan_stmt_sret(const Statement *stmt) {
    if (stmt == NULL) {
        return 0;
    }
    int32_t best = 0;
    int32_t cur = 0;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                cur = ppc_scan_stmt_sret(LIST_AT(stmt->block, Statement, i));
                if (cur > best) { best = cur; }
            }
            return best;
        case STATEMENT_DECLARATION:
            return ppc_scan_expr_sret(stmt->declaration.initial);
        case STATEMENT_ASSIGNMENT:
            return ppc_scan_expr_sret(stmt->assignment.target) + ppc_scan_expr_sret(stmt->assignment.value);
        case STATEMENT_INCREMENT:
            return ppc_scan_expr_sret(stmt->increment.target);
        case STATEMENT_CALL:
            return ppc_scan_expr_sret(stmt->call);
        case STATEMENT_RETURN:
            return ppc_scan_expr_sret(stmt->return_value);
        case STATEMENT_IF:
            best = ppc_scan_expr_sret(stmt->if_statement.condition);
            cur = ppc_scan_stmt_sret(stmt->if_statement.then_branch);
            if (cur > best) { best = cur; }
            cur = ppc_scan_stmt_sret(stmt->if_statement.else_branch);
            return cur > best ? cur : best;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            best = ppc_scan_expr_sret(stmt->while_statement.condition);
            cur = ppc_scan_stmt_sret(stmt->while_statement.body);
            return cur > best ? cur : best;
        case STATEMENT_FOR:
            best = ppc_scan_stmt_sret(stmt->for_statement.initial);
            cur = ppc_scan_expr_sret(stmt->for_statement.condition);
            if (cur > best) { best = cur; }
            cur = ppc_scan_stmt_sret(stmt->for_statement.step);
            if (cur > best) { best = cur; }
            cur = ppc_scan_stmt_sret(stmt->for_statement.body);
            return cur > best ? cur : best;
        case STATEMENT_SWITCH:
            best = ppc_scan_expr_sret(stmt->switch_statement.value);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                cur = ppc_scan_stmt_sret(LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body);
                if (cur > best) { best = cur; }
            }
            return best;
        case STATEMENT_DEFER:
            return ppc_scan_stmt_sret(stmt->defer_body);
        case STATEMENT_MULTI_BIND:
            return ppc_scan_expr_sret(stmt->multi_bind.call);
        case STATEMENT_GO:
            return ppc_scan_expr_sret(stmt->go_statement.call);
        default:
            return 0;
    }
}
