#include "checking/check_go_races_internal.h"

#include <string.h>

static bool is_sync_global(const GlobalVariable *g) {
    if (g->shape == NULL || g->shape->kind != TYPE_STRUCT || g->shape->struct_name == NULL) {
        return false;
    }
    const char *n = g->shape->struct_name;
    return strcmp(n, "WaitGroup") == 0 || strcmp(n, "Mutex") == 0 ||
           strcmp(n, "Channel") == 0 || strcmp(n, "StringChannel") == 0;
}

static int find_global_index(const Program *program, const Symbol *sym) {
    if (sym == NULL || sym->kind != SYMBOL_GLOBAL) {
        return -1;
    }
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (g->symbol == sym) {
            return (!g->is_library && !g->is_const && !is_sync_global(g)) ? i : -1;
        }
    }
    return -1;
}

static bool call_name_is(const Expression *call, const char *a, const char *b) {
    const char *n = call->call.name != NULL ? call->call.name : (call->call.target != NULL ? call->call.target->name : NULL);
    return n != NULL && (strcmp(n, a) == 0 || strcmp(n, b) == 0);
}

static bool is_atomic_call(const Expression *call) {
    const char *n = call->call.name != NULL ? call->call.name : (call->call.target != NULL ? call->call.target->name : NULL);
    return n != NULL && (strncmp(n, "atomic_", 7) == 0 || strncmp(n, "futex_", 6) == 0);
}

static const Symbol *global_root(const Expression *expr) {
    while (expr != NULL) {
        if (expr->kind == EXPRESSION_NAME) {
            return (expr->name.symbol != NULL && expr->name.symbol->kind == SYMBOL_GLOBAL) ? expr->name.symbol : NULL;
        }
        if (expr->kind == EXPRESSION_FIELD) {
            expr = expr->field.base;
        } else if (expr->kind == EXPRESSION_INDEX) {
            expr = expr->index.base;
        } else if (expr->kind == EXPRESSION_DEREF || expr->kind == EXPRESSION_CAST) {
            expr = expr->kind == EXPRESSION_DEREF ? expr->unary.operand : expr->cast.operand;
        } else {
            return NULL;
        }
    }
    return NULL;
}

static void record_access(RaceScan *scan, const Symbol *sym, bool is_write, int line, int col, const char *path) {
    if (scan->mutex_depth > 0) {
        return;
    }
    int gi = find_global_index(scan->program, sym);
    if (gi < 0) {
        return;
    }
    GlobalRaceInfo *slot = &scan->info[gi];
    if (scan->in_go) {
        if (is_write) {
            if (!slot->go_write) {
                slot->line = line;
                slot->col = col;
                slot->path = path;
            }
            slot->go_write = true;
        } else {
            slot->go_read = true;
        }
    } else if (is_write && scan->seen_go) {
        if (slot->line == 0) {
            slot->line = line;
            slot->col = col;
            slot->path = path;
        }
        slot->main_write_after_go = true;
    }
}

static void scan_race_expr(RaceScan *scan, const Expression *expr, const char *path) {
    if (expr == NULL) {
        return;
    }
    if (expr->kind == EXPRESSION_NAME) {
        record_access(scan, expr->name.symbol, false, expr->line, expr->column, path);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (call_name_is(expr, "__rz_coro_spawn", "__rz_go_spawn")) {
            scan->seen_go = true;
        }
        bool atomic = is_atomic_call(expr);
        for (int i = atomic ? 1 : 0; i < expr->call.arguments.count; i++) {
            scan_race_expr(scan, LIST_AT(expr->call.arguments, Expression, i), path);
        }
        return;
    }
    if (expr->kind == EXPRESSION_BINARY) {
        scan_race_expr(scan, expr->binary.left, path);
        scan_race_expr(scan, expr->binary.right, path);
    } else if (expr->kind == EXPRESSION_UNARY || expr->kind == EXPRESSION_DEREF) {
        scan_race_expr(scan, expr->unary.operand, path);
    } else if (expr->kind == EXPRESSION_CAST) {
        scan_race_expr(scan, expr->cast.operand, path);
    } else if (expr->kind == EXPRESSION_INDEX) {
        scan_race_expr(scan, expr->index.base, path);
        scan_race_expr(scan, expr->index.index, path);
    } else if (expr->kind == EXPRESSION_FIELD) {
        scan_race_expr(scan, expr->field.base, path);
    } else if (expr->kind == EXPRESSION_CONDITIONAL) {
        scan_race_expr(scan, expr->conditional.condition, path);
        scan_race_expr(scan, expr->conditional.when_true, path);
        scan_race_expr(scan, expr->conditional.when_false, path);
    }
}

void go_race_scan_stmt(RaceScan *scan, const Statement *stmt, const char *path) {
    if (stmt == NULL) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK: {
            int saved = scan->mutex_depth;
            for (int i = 0; i < stmt->block.count; i++) {
                go_race_scan_stmt(scan, LIST_AT(stmt->block, Statement, i), path);
            }
            scan->mutex_depth = saved;
            return;
        }
        case STATEMENT_DECLARATION:
            scan_race_expr(scan, stmt->declaration.initial, path);
            return;
        case STATEMENT_ASSIGNMENT: {
            const Symbol *root = global_root(stmt->assignment.target);
            if (root != NULL) {
                record_access(scan, root, true, stmt->line, stmt->column, path);
            }
            scan_race_expr(scan, stmt->assignment.value, path);
            return;
        }
        case STATEMENT_INCREMENT: {
            const Symbol *root = global_root(stmt->increment.target);
            if (root != NULL) {
                record_access(scan, root, true, stmt->line, stmt->column, path);
            }
            return;
        }
        case STATEMENT_IF:
            scan_race_expr(scan, stmt->if_statement.condition, path);
            go_race_scan_stmt(scan, stmt->if_statement.then_branch, path);
            go_race_scan_stmt(scan, stmt->if_statement.else_branch, path);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            scan_race_expr(scan, stmt->while_statement.condition, path);
            go_race_scan_stmt(scan, stmt->while_statement.body, path);
            return;
        case STATEMENT_FOR:
            go_race_scan_stmt(scan, stmt->for_statement.initial, path);
            scan_race_expr(scan, stmt->for_statement.condition, path);
            go_race_scan_stmt(scan, stmt->for_statement.step, path);
            go_race_scan_stmt(scan, stmt->for_statement.body, path);
            return;
        case STATEMENT_SWITCH:
            scan_race_expr(scan, stmt->switch_statement.value, path);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                go_race_scan_stmt(scan, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, path);
            }
            return;
        case STATEMENT_RETURN:
            scan_race_expr(scan, stmt->return_value, path);
            return;
        case STATEMENT_CALL:
            if (stmt->call != NULL && call_name_is(stmt->call, "mutex_lock", "Mutex__Lock")) {
                scan->mutex_depth++;
                return;
            }
            if (stmt->call != NULL && call_name_is(stmt->call, "mutex_unlock", "Mutex__Unlock")) {
                scan->mutex_depth = scan->mutex_depth > 0 ? scan->mutex_depth - 1 : 0;
                return;
            }
            scan_race_expr(scan, stmt->call, path);
            return;
        default:
            return;
    }
}
