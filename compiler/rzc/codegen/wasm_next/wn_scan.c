#include "codegen/wasm_next/wn_internal.h"

static int32_t scan_expr_sret(const Expression *e) {
    if (e == NULL) { return 0; }
    int32_t total = 0;
    switch (e->kind) {
        case EXPRESSION_CALL:
            if (wn_is_sret(e->shape)) { total += (shape_size(e->shape) + 15) & ~15; }
            for (int i = 0; i < e->call.arguments.count; i++) {
                total += scan_expr_sret(LIST_AT(e->call.arguments, Expression, i));
            }
            total += scan_expr_sret(e->call.callee);
            break;
        case EXPRESSION_LIST:
            if (wn_is_sret(e->shape)) { total += (shape_size(e->shape) + 15) & ~15; }
            for (int i = 0; i < e->list.count; i++) {
                total += scan_expr_sret(LIST_AT(e->list, Expression, i));
            }
            break;
        case EXPRESSION_BINARY:
            total = scan_expr_sret(e->binary.left) + scan_expr_sret(e->binary.right);
            break;
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
        case EXPRESSION_DEREF: total = scan_expr_sret(e->unary.operand); break;
        case EXPRESSION_CAST: total = scan_expr_sret(e->cast.operand); break;
        case EXPRESSION_FIELD: total = scan_expr_sret(e->field.base); break;
        case EXPRESSION_INDEX:
            total = scan_expr_sret(e->index.base) + scan_expr_sret(e->index.index);
            break;
        case EXPRESSION_CONDITIONAL:
            total = scan_expr_sret(e->conditional.condition) +
                    scan_expr_sret(e->conditional.when_true) +
                    scan_expr_sret(e->conditional.when_false);
            break;
        case EXPRESSION_NEW: total = scan_expr_sret(e->allocation.count); break;
        default: break;
    }
    return total;
}

int32_t wn_scan_stmt_sret(const Statement *s) {
    if (s == NULL) { return 0; }
    int32_t m = 0;
    switch (s->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < s->block.count; i++) {
                int32_t v = wn_scan_stmt_sret(LIST_AT(s->block, Statement, i));
                if (v > m) { m = v; }
            }
            break;
        case STATEMENT_DECLARATION: m = scan_expr_sret(s->declaration.initial); break;
        case STATEMENT_ASSIGNMENT:
            m = scan_expr_sret(s->assignment.target) + scan_expr_sret(s->assignment.value);
            break;
        case STATEMENT_CALL: m = scan_expr_sret(s->call); break;
        case STATEMENT_RETURN: m = scan_expr_sret(s->return_value); break;
        case STATEMENT_IF: {
            int32_t a = wn_scan_stmt_sret(s->if_statement.then_branch);
            int32_t b = wn_scan_stmt_sret(s->if_statement.else_branch);
            m = scan_expr_sret(s->if_statement.condition) + (a > b ? a : b);
            break;
        }
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            m = scan_expr_sret(s->while_statement.condition) + wn_scan_stmt_sret(s->while_statement.body);
            break;
        case STATEMENT_FOR:
            m = wn_scan_stmt_sret(s->for_statement.initial) + scan_expr_sret(s->for_statement.condition) +
                wn_scan_stmt_sret(s->for_statement.step) + wn_scan_stmt_sret(s->for_statement.body);
            break;
        case STATEMENT_SWITCH:
            m = scan_expr_sret(s->switch_statement.value);
            for (int i = 0; i < s->switch_statement.cases.count; i++) {
                int32_t v = wn_scan_stmt_sret(LIST_AT(s->switch_statement.cases, SwitchCase, i)->body);
                if (v > m) { m = v; }
            }
            break;
        case STATEMENT_DEFER: m = wn_scan_stmt_sret(s->defer_body); break;
        case STATEMENT_MULTI_BIND: m = scan_expr_sret(s->multi_bind.call); break;
        case STATEMENT_GO: m = scan_expr_sret(s->go_statement.call); break;
        default: break;
    }
    return m;
}
