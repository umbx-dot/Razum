#include "checking/lower_go_internal.h"

#include <string.h>

#include "common/arena.h"

static bool list_has_name(const PointerList *list, const char *name) {
    for (int i = 0; i < list->count; i++) {
        if (strcmp(LIST_AT(*list, const char, i), name) == 0) {
            return true;
        }
    }
    return false;
}

static bool has_captured_symbol(const PointerList *captures, const Symbol *symbol) {
    for (int i = 0; i < captures->count; i++) {
        if (LIST_AT(*captures, Symbol, i) == symbol) {
            return true;
        }
    }
    return false;
}

static void scan_expr(CaptureScan *scan, const Expression *expr) {
    if (expr == NULL) {
        return;
    }
    switch (expr->kind) {
        case EXPRESSION_NAME: {
            const char *name = expr->name.name;
            if (list_has_name(&scan->locals, name)) {
                return;
            }
            Symbol *sym = scopes_find(&scan->checker->scopes, name);
            if (sym != NULL && sym->kind != SYMBOL_GLOBAL && !sym->is_const &&
                !has_captured_symbol(&scan->captures, sym)) {
                arena_list_push(&scan->captures, sym);
            }
            break;
        }
        case EXPRESSION_CALL:
            scan_expr(scan, expr->call.callee);
            for (int i = 0; i < expr->call.arguments.count; i++) {
                scan_expr(scan, LIST_AT(expr->call.arguments, Expression, i));
            }
            break;
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
        case EXPRESSION_DEREF:
            scan_expr(scan, expr->unary.operand);
            break;
        case EXPRESSION_BINARY:
            scan_expr(scan, expr->binary.left);
            scan_expr(scan, expr->binary.right);
            break;
        case EXPRESSION_CAST:
            scan_expr(scan, expr->cast.operand);
            break;
        case EXPRESSION_INDEX:
            scan_expr(scan, expr->index.base);
            scan_expr(scan, expr->index.index);
            break;
        case EXPRESSION_FIELD:
            scan_expr(scan, expr->field.base);
            break;
        case EXPRESSION_CONDITIONAL:
            scan_expr(scan, expr->conditional.condition);
            scan_expr(scan, expr->conditional.when_true);
            scan_expr(scan, expr->conditional.when_false);
            break;
        case EXPRESSION_NEW:
            scan_expr(scan, expr->allocation.count);
            break;
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                scan_expr(scan, LIST_AT(expr->list, Expression, i));
            }
            break;
        default:
            break;
    }
}

void lower_go_scan_stmt(CaptureScan *scan, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK: {
            int saved = scan->locals.count;
            for (int i = 0; i < stmt->block.count; i++) {
                lower_go_scan_stmt(scan, LIST_AT(stmt->block, Statement, i));
            }
            scan->locals.count = saved;
            break;
        }
        case STATEMENT_DECLARATION:
            scan_expr(scan, stmt->declaration.initial);
            arena_list_push(&scan->locals, (void *)stmt->declaration.name);
            break;
        case STATEMENT_MULTI_BIND:
            scan_expr(scan, stmt->multi_bind.call);
            if (stmt->multi_bind.is_declare) {
                for (int i = 0; i < stmt->multi_bind.targets.count; i++) {
                    arena_list_push(&scan->locals, stmt->multi_bind.targets.items[i]);
                }
            }
            break;
        case STATEMENT_ASSIGNMENT:
            scan_expr(scan, stmt->assignment.target);
            scan_expr(scan, stmt->assignment.value);
            break;
        case STATEMENT_INCREMENT:
            scan_expr(scan, stmt->increment.target);
            break;
        case STATEMENT_IF:
            scan_expr(scan, stmt->if_statement.condition);
            lower_go_scan_stmt(scan, stmt->if_statement.then_branch);
            lower_go_scan_stmt(scan, stmt->if_statement.else_branch);
            break;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            scan_expr(scan, stmt->while_statement.condition);
            lower_go_scan_stmt(scan, stmt->while_statement.body);
            break;
        case STATEMENT_FOR: {
            int saved = scan->locals.count;
            if (stmt->for_statement.iterable != NULL) {
                scan_expr(scan, stmt->for_statement.iterable);
                if (stmt->for_statement.index_name != NULL) {
                    arena_list_push(&scan->locals, (void *)stmt->for_statement.index_name);
                }
                if (stmt->for_statement.element_name != NULL) {
                    arena_list_push(&scan->locals, (void *)stmt->for_statement.element_name);
                }
            } else {
                lower_go_scan_stmt(scan, stmt->for_statement.initial);
                scan_expr(scan, stmt->for_statement.condition);
                lower_go_scan_stmt(scan, stmt->for_statement.step);
            }
            lower_go_scan_stmt(scan, stmt->for_statement.body);
            scan->locals.count = saved;
            break;
        }
        case STATEMENT_SWITCH:
            scan_expr(scan, stmt->switch_statement.value);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                const SwitchCase *entry = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
                for (int j = 0; j < entry->values.count; j++) {
                    scan_expr(scan, LIST_AT(entry->values, Expression, j));
                }
                lower_go_scan_stmt(scan, entry->body);
            }
            break;
        case STATEMENT_RETURN:
            scan_expr(scan, stmt->return_value);
            for (int i = 0; i < stmt->extra_return_values.count; i++) {
                scan_expr(scan, LIST_AT(stmt->extra_return_values, Expression, i));
            }
            break;
        case STATEMENT_CALL:
            scan_expr(scan, stmt->call);
            break;
        case STATEMENT_DEFER:
            lower_go_scan_stmt(scan, stmt->defer_body);
            break;
        case STATEMENT_GO:
            scan_expr(scan, stmt->go_statement.call);
            for (int i = 0; i < stmt->go_statement.arguments.count; i++) {
                scan_expr(scan, LIST_AT(stmt->go_statement.arguments, Expression, i));
            }
            if (stmt->go_statement.body != NULL) {
                int saved = scan->locals.count;
                for (int i = 0; i < stmt->go_statement.parameters.count; i++) {
                    arena_list_push(&scan->locals, (void *)LIST_AT(stmt->go_statement.parameters, Parameter, i)->name);
                }
                lower_go_scan_stmt(scan, stmt->go_statement.body);
                scan->locals.count = saved;
            }
            break;
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE:
        case STATEMENT_ASM:
            break;
    }
}
