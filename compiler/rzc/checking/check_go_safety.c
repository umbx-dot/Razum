#include "checking/lower_go_internal.h"

#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static bool is_sync_struct_name(const char *name) {
    return name != NULL && (strcmp(name, "WaitGroup") == 0 || strcmp(name, "Mutex") == 0 ||
                            strcmp(name, "Channel") == 0 || strcmp(name, "StringChannel") == 0);
}

static bool is_sync_shape(const Shape *s) {
    if (s == NULL) {
        return false;
    }
    if (s->kind == TYPE_STRUCT) {
        return is_sync_struct_name(s->struct_name);
    }
    return s->kind == TYPE_POINTER && s->element != NULL && s->element->kind == TYPE_STRUCT &&
           is_sync_struct_name(s->element->struct_name);
}

static const Symbol *base_local_symbol(const Expression *expr) {
    while (expr != NULL) {
        if (expr->kind == EXPRESSION_NAME) {
            const Symbol *s = expr->name.symbol;
            return (s != NULL && s->kind != SYMBOL_GLOBAL) ? s : NULL;
        }
        if (expr->kind == EXPRESSION_FIELD) {
            expr = expr->field.base;
        } else if (expr->kind == EXPRESSION_INDEX) {
            expr = expr->index.base;
        } else if (expr->kind == EXPRESSION_CALL && expr->call.is_slice && expr->call.arguments.count > 0) {
            expr = LIST_AT(expr->call.arguments, Expression, 0);
        } else if (expr->kind == EXPRESSION_CAST) {
            expr = expr->cast.operand;
        } else {
            return NULL;
        }
    }
    return NULL;
}

static const Symbol *find_local_ref_root(const Expression *expr, bool *is_stack_addr, bool *is_heap_ptr) {
    *is_stack_addr = false;
    *is_heap_ptr = false;
    if (expr == NULL) {
        return NULL;
    }
    if (expr->kind == EXPRESSION_ADDRESS) {
        const Symbol *s = base_local_symbol(expr->unary.operand);
        *is_stack_addr = s != NULL;
        return s;
    }
    if (expr->kind == EXPRESSION_CALL && expr->call.is_slice && expr->call.arguments.count > 0) {
        const Symbol *s = base_local_symbol(LIST_AT(expr->call.arguments, Expression, 0));
        *is_stack_addr = s != NULL;
        return s;
    }
    if (expr->kind == EXPRESSION_NAME && expr->name.symbol != NULL && expr->name.symbol->kind != SYMBOL_GLOBAL) {
        const Symbol *s = expr->name.symbol;
        if (s->shape != NULL && (s->shape->count > 0 || s->shape->kind == TYPE_STRUCT ||
                                 owns_storage(s->shape) || s->is_reference)) {
            return s;
        }
        if (s->shape != NULL && s->shape->kind == TYPE_POINTER && !is_sync_shape(s->shape)) {
            *is_heap_ptr = true;
            return s;
        }
    }
    return NULL;
}

static bool is_disjoint_loop_index(const Expression *arg, const Symbol *loop_var) {
    if (arg == NULL || loop_var == NULL) {
        return false;
    }
    const Expression *inner = arg->kind == EXPRESSION_ADDRESS ? arg->unary.operand : arg;
    while (inner != NULL && inner->kind == EXPRESSION_FIELD) {
        inner = inner->field.base;
    }
    if (inner != NULL && inner->kind == EXPRESSION_INDEX && inner->index.index != NULL &&
        inner->index.index->kind == EXPRESSION_NAME) {
        return inner->index.index->name.symbol == loop_var;
    }
    return false;
}

static bool matches_wg_expr(const Expression *arg, const Symbol *wg) {
    if (arg != NULL && arg->kind == EXPRESSION_ADDRESS) {
        arg = arg->unary.operand;
    }
    if (arg == NULL || arg->kind != EXPRESSION_NAME) {
        return false;
    }
    return arg->name.symbol == wg || (wg->name != NULL && arg->name.name != NULL && strcmp(arg->name.name, wg->name) == 0);
}

static bool stmt_waits_on_wg(const Statement *stmt, const Symbol *wg) {
    if (stmt == NULL) {
        return false;
    }
    switch (stmt->kind) {
        case STATEMENT_CALL:
            if (stmt->call == NULL) {
                return false;
            }
            if (stmt->call->call.name != NULL && stmt->call->call.arguments.count == 1 &&
                (strcmp(stmt->call->call.name, "wait_group_wait") == 0 ||
                 strcmp(stmt->call->call.name, "WaitGroup__Wait") == 0)) {
                return matches_wg_expr(LIST_AT(stmt->call->call.arguments, Expression, 0), wg);
            }
            return stmt->call->call.callee != NULL && stmt->call->call.callee->kind == EXPRESSION_FIELD &&
                   stmt->call->call.callee->field.name != NULL &&
                   strcmp(stmt->call->call.callee->field.name, "Wait") == 0 &&
                   matches_wg_expr(stmt->call->call.callee->field.base, wg);
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                if (stmt_waits_on_wg(LIST_AT(stmt->block, Statement, i), wg)) { return true; }
            }
            return false;
        case STATEMENT_IF:
            return stmt_waits_on_wg(stmt->if_statement.then_branch, wg) ||
                   stmt_waits_on_wg(stmt->if_statement.else_branch, wg);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return stmt_waits_on_wg(stmt->while_statement.body, wg);
        case STATEMENT_FOR:
            return stmt_waits_on_wg(stmt->for_statement.body, wg);
        case STATEMENT_DEFER:
            return stmt_waits_on_wg(stmt->defer_body, wg);
        default:
            return false;
    }
}

void check_go_call_safety(Checker *checker, const Expression *call, const Function *target, int line, int col) {
    for (int i = 0; i < call->call.arguments.count; i++) {
        const Expression *arg = LIST_AT(call->call.arguments, Expression, i);
        bool is_stack_addr = false;
        bool is_heap_ptr = false;
        const Symbol *root = find_local_ref_root(arg, &is_stack_addr, &is_heap_ptr);
        if (root == NULL) {
            continue;
        }
        const char *sname = (root->shape != NULL && root->shape->kind == TYPE_STRUCT) ? root->shape->struct_name : NULL;
        if (checker->go_scope_wg != NULL && (is_heap_ptr || root->scope_depth <= checker->go_scope_depth)) {
            if (is_sync_shape(root->shape)) {
                continue;
            }
            bool is_mut = target == NULL ? (is_stack_addr || is_heap_ptr) : false;
            if (target != NULL && target->body != NULL && i < target->parameters.count) {
                const Symbol *psym = LIST_AT(target->parameters, Parameter, i)->symbol;
                is_mut = psym != NULL && go_stmt_mutates_param(target->body, psym, 0);
            }
            bool disjoint = checker->loop_depth == checker->go_scope_loop_depth + 1 &&
                            is_disjoint_loop_index(arg, checker->go_scope_loop_var);
            if (is_mut && checker->loop_depth > checker->go_scope_loop_depth && !disjoint) {
                compile_error(line, col,
                              "data race: local '%s' is mutably borrowed across loop-spawned 'go' tasks; use atomic_*, Mutex, or distinct elements (&arr[i])",
                              root->name);
            }
            if (checker->go_scope_borrows != NULL) {
                for (int b = 0; b < checker->go_scope_borrows->count; b++) {
                    const GoScopeBorrow *prev = LIST_AT(*checker->go_scope_borrows, GoScopeBorrow, b);
                    if (prev->symbol == root && (prev->is_mut || is_mut)) {
                        compile_error(line, col,
                                      "data race: local '%s' is mutated and accessed concurrently in 'go scope'; use atomic_*, Mutex, or separate variables",
                                      root->name);
                    }
                }
                GoScopeBorrow *entry = arena_alloc(sizeof *entry);
                *entry = (GoScopeBorrow){.symbol = root, .is_mut = is_mut, .line = line, .col = col};
                list_push(checker->go_scope_borrows, entry);
            }
            continue;
        }
        if (is_heap_ptr) {
            continue;
        }
        if (sname != NULL && strcmp(sname, "WaitGroup") == 0 &&
            checker->function != NULL && stmt_waits_on_wg(checker->function->body, root)) {
            continue;
        }
        compile_error(line, col,
                      "cannot pass reference to local '%s' into detached 'go' (coroutine may outlive this stack frame); wrap in 'go scope { ... }' or pass clone(%s)",
                      root->name, root->name);
    }
}
