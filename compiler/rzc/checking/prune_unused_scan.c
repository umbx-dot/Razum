#include "checking/prune_unused_internal.h"

#include "common/diagnostics.h"

static int find_local_index(const Function *function, const Symbol *symbol) {
    if (symbol == NULL || symbol->kind != SYMBOL_LOCAL) {
        return -1;
    }
    for (int i = 0; i < function->locals.count; i++) {
        if (LIST_AT(function->locals, Symbol, i) == symbol) {
            return i;
        }
    }
    return -1;
}

static void check_self_comparison(const Function *function, const Expression *expr) {
    if (function->is_library || expr == NULL || expr->kind != EXPRESSION_BINARY) {
        return;
    }
    Operator op = expr->binary.operator;
    if (op != OP_EQUAL && op != OP_NOT_EQUAL && op != OP_LESS && op != OP_LESS_EQUAL &&
        op != OP_GREATER && op != OP_GREATER_EQUAL) {
        return;
    }
    const Expression *left = expr->binary.left;
    const Expression *right = expr->binary.right;
    if (left == NULL || right == NULL || left->kind != EXPRESSION_NAME || right->kind != EXPRESSION_NAME) {
        return;
    }
    if (left->name.symbol == NULL || left->name.symbol != right->name.symbol) {
        return;
    }
    if (is_floating(left->type) || left->name.symbol->name == NULL || left->name.symbol->name[0] == '@') {
        return;
    }
    bool always_true = op == OP_EQUAL || op == OP_LESS_EQUAL || op == OP_GREATER_EQUAL;
    compile_warning(expr->line, expr->column,
                    "comparison of '%s' with itself is always %s",
                    left->name.symbol->name, always_true ? "true" : "false");
}

static void scan_expr_usage(LocalUsage *usage, const Expression *expr) {
    if (expr == NULL) {
        return;
    }
    switch (expr->kind) {
        case EXPRESSION_NAME: {
            int idx = find_local_index(usage->function, expr->name.symbol);
            if (idx >= 0) {
                usage->reads[idx]++;
            }
            return;
        }
        case EXPRESSION_ADDRESS:
            if (expr->is_multi_out_arg && expr->unary.operand != NULL &&
                expr->unary.operand->kind == EXPRESSION_NAME) {
                return;
            }
            scan_expr_usage(usage, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
        case EXPRESSION_UNARY:
            scan_expr_usage(usage, expr->unary.operand);
            return;
        case EXPRESSION_BINARY:
            check_self_comparison(usage->function, expr);
            scan_expr_usage(usage, expr->binary.left);
            scan_expr_usage(usage, expr->binary.right);
            return;
        case EXPRESSION_CAST:
            scan_expr_usage(usage, expr->cast.operand);
            return;
        case EXPRESSION_FIELD:
            scan_expr_usage(usage, expr->field.base);
            return;
        case EXPRESSION_INDEX:
            scan_expr_usage(usage, expr->index.base);
            scan_expr_usage(usage, expr->index.index);
            return;
        case EXPRESSION_CALL:
            scan_expr_usage(usage, expr->call.callee);
            for (int i = 0; i < expr->call.arguments.count; i++) {
                scan_expr_usage(usage, LIST_AT(expr->call.arguments, Expression, i));
            }
            return;
        case EXPRESSION_NEW:
            scan_expr_usage(usage, expr->allocation.count);
            return;
        case EXPRESSION_CONDITIONAL:
            scan_expr_usage(usage, expr->conditional.condition);
            scan_expr_usage(usage, expr->conditional.when_true);
            scan_expr_usage(usage, expr->conditional.when_false);
            return;
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                scan_expr_usage(usage, LIST_AT(expr->list, Expression, i));
            }
            return;
        default:
            return;
    }
}

void prune_unused_scan_stmt_usage(LocalUsage *usage, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                prune_unused_scan_stmt_usage(usage, LIST_AT(stmt->block, Statement, i));
            }
            return;
        case STATEMENT_DECLARATION:
            scan_expr_usage(usage, stmt->declaration.initial);
            return;
        case STATEMENT_ASSIGNMENT:
            if (stmt->assignment.operator == OP_ASSIGN &&
                stmt->assignment.target != NULL &&
                stmt->assignment.target->kind == EXPRESSION_NAME) {
                int idx = find_local_index(usage->function, stmt->assignment.target->name.symbol);
                if (idx >= 0) {
                    usage->writes[idx]++;
                }
            } else {
                scan_expr_usage(usage, stmt->assignment.target);
            }
            scan_expr_usage(usage, stmt->assignment.value);
            return;
        case STATEMENT_INCREMENT:
            scan_expr_usage(usage, stmt->increment.target);
            return;
        case STATEMENT_IF:
            scan_expr_usage(usage, stmt->if_statement.condition);
            prune_unused_scan_stmt_usage(usage, stmt->if_statement.then_branch);
            prune_unused_scan_stmt_usage(usage, stmt->if_statement.else_branch);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            scan_expr_usage(usage, stmt->while_statement.condition);
            prune_unused_scan_stmt_usage(usage, stmt->while_statement.body);
            return;
        case STATEMENT_FOR:
            prune_unused_scan_stmt_usage(usage, stmt->for_statement.initial);
            scan_expr_usage(usage, stmt->for_statement.condition);
            prune_unused_scan_stmt_usage(usage, stmt->for_statement.step);
            prune_unused_scan_stmt_usage(usage, stmt->for_statement.body);
            return;
        case STATEMENT_SWITCH:
            scan_expr_usage(usage, stmt->switch_statement.value);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                prune_unused_scan_stmt_usage(usage, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body);
            }
            return;
        case STATEMENT_RETURN:
            scan_expr_usage(usage, stmt->return_value);
            return;
        case STATEMENT_CALL:
            scan_expr_usage(usage, stmt->call);
            return;
        case STATEMENT_ASM:
            usage->has_asm = true;
            return;
        default:
            return;
    }
}
