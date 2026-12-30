#include "checking/check_go_races_internal.h"

#include <stdlib.h>

#include "common/diagnostics.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static int find_fn_index(const Program *program, const Function *fn) {
    if (fn == NULL) {
        return -1;
    }
    for (int i = 0; i < program->functions.count; i++) {
        if (LIST_AT(program->functions, Function, i) == fn) {
            return i;
        }
    }
    return -1;
}

static void mark_calls_stmt(const Program *program, const Statement *stmt, bool *concurrent, PointerList *queue);

static void mark_calls_expr(const Program *program, const Expression *expr, bool *concurrent, PointerList *queue) {
    if (expr == NULL) {
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (expr->call.callee != NULL) {
            for (int f = 0; f < program->functions.count; f++) {
                Function *cand = LIST_AT(program->functions, Function, f);
                if (cand->address_taken && !cand->is_library && cand->body_checked && !concurrent[f]) {
                    concurrent[f] = true;
                    list_push(queue, cand);
                }
            }
        }
        if (expr->call.target != NULL && !expr->call.target->is_library) {
            int idx = find_fn_index(program, expr->call.target);
            if (idx >= 0 && !concurrent[idx]) {
                concurrent[idx] = true;
                list_push(queue, expr->call.target);
            }
        }
        mark_calls_expr(program, expr->call.callee, concurrent, queue);
        for (int i = 0; i < expr->call.arguments.count; i++) {
            mark_calls_expr(program, LIST_AT(expr->call.arguments, Expression, i), concurrent, queue);
        }
        return;
    }
    if (expr->kind == EXPRESSION_BINARY) {
        mark_calls_expr(program, expr->binary.left, concurrent, queue);
        mark_calls_expr(program, expr->binary.right, concurrent, queue);
    } else if (expr->kind == EXPRESSION_UNARY || expr->kind == EXPRESSION_ADDRESS || expr->kind == EXPRESSION_DEREF) {
        mark_calls_expr(program, expr->unary.operand, concurrent, queue);
    } else if (expr->kind == EXPRESSION_CAST) {
        mark_calls_expr(program, expr->cast.operand, concurrent, queue);
    } else if (expr->kind == EXPRESSION_INDEX) {
        mark_calls_expr(program, expr->index.base, concurrent, queue);
        mark_calls_expr(program, expr->index.index, concurrent, queue);
    } else if (expr->kind == EXPRESSION_FIELD) {
        mark_calls_expr(program, expr->field.base, concurrent, queue);
    } else if (expr->kind == EXPRESSION_CONDITIONAL) {
        mark_calls_expr(program, expr->conditional.condition, concurrent, queue);
        mark_calls_expr(program, expr->conditional.when_true, concurrent, queue);
        mark_calls_expr(program, expr->conditional.when_false, concurrent, queue);
    }
}

static void mark_calls_stmt(const Program *program, const Statement *stmt, bool *concurrent, PointerList *queue) {
    if (stmt == NULL) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                mark_calls_stmt(program, LIST_AT(stmt->block, Statement, i), concurrent, queue);
            }
            return;
        case STATEMENT_DECLARATION:
            mark_calls_expr(program, stmt->declaration.initial, concurrent, queue);
            return;
        case STATEMENT_ASSIGNMENT:
            mark_calls_expr(program, stmt->assignment.target, concurrent, queue);
            mark_calls_expr(program, stmt->assignment.value, concurrent, queue);
            return;
        case STATEMENT_INCREMENT:
            mark_calls_expr(program, stmt->increment.target, concurrent, queue);
            return;
        case STATEMENT_IF:
            mark_calls_expr(program, stmt->if_statement.condition, concurrent, queue);
            mark_calls_stmt(program, stmt->if_statement.then_branch, concurrent, queue);
            mark_calls_stmt(program, stmt->if_statement.else_branch, concurrent, queue);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            mark_calls_expr(program, stmt->while_statement.condition, concurrent, queue);
            mark_calls_stmt(program, stmt->while_statement.body, concurrent, queue);
            return;
        case STATEMENT_FOR:
            mark_calls_stmt(program, stmt->for_statement.initial, concurrent, queue);
            mark_calls_expr(program, stmt->for_statement.condition, concurrent, queue);
            mark_calls_stmt(program, stmt->for_statement.step, concurrent, queue);
            mark_calls_stmt(program, stmt->for_statement.body, concurrent, queue);
            return;
        case STATEMENT_SWITCH:
            mark_calls_expr(program, stmt->switch_statement.value, concurrent, queue);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                mark_calls_stmt(program, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, concurrent, queue);
            }
            return;
        case STATEMENT_RETURN:
            mark_calls_expr(program, stmt->return_value, concurrent, queue);
            return;
        case STATEMENT_CALL:
            mark_calls_expr(program, stmt->call, concurrent, queue);
            return;
        default:
            return;
    }
}

void check_go_races(const Program *program) {
    if (program->functions.count == 0 || program->globals.count == 0) {
        return;
    }
    bool *concurrent = calloc((size_t)program->functions.count, sizeof *concurrent);
    GlobalRaceInfo *info = calloc((size_t)program->globals.count, sizeof *info);
    PointerList queue = {0};

    for (int i = 0; i < program->functions.count; i++) {
        Function *fn = LIST_AT(program->functions, Function, i);
        if (fn->is_go_entry && !fn->is_library && fn->body_checked) {
            concurrent[i] = true;
            list_push(&queue, fn);
        }
    }
    while (queue.count > 0) {
        const Function *fn = LIST_AT(queue, Function, --queue.count);
        mark_calls_stmt(program, fn->body, concurrent, &queue);
    }
    free(queue.items);

    RaceScan scan = {.program = program, .concurrent = concurrent, .info = info};
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if (fn->is_library || !fn->body_checked || fn->body == NULL) {
            continue;
        }
        scan.in_go = concurrent[i];
        scan.seen_go = false;
        scan.mutex_depth = 0;
        go_race_scan_stmt(&scan, fn->body, fn->source_path);
    }

    const char *prev_path = diagnostic_source_path;
#ifdef RAZUM_NATIVE_FRONTEND
    size_t gcount = (size_t)program->globals.count;
    uint8_t *gw = calloc(gcount, 1);
    uint8_t *gr = calloc(gcount, 1);
    uint8_t *mw = calloc(gcount, 1);
    uint8_t *ex = calloc(gcount, 1);
    uint8_t *races = calloc(gcount, 1);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        gw[i] = info[i].go_write ? 1 : 0;
        gr[i] = info[i].go_read ? 1 : 0;
        mw[i] = info[i].main_write_after_go ? 1 : 0;
        ex[i] = (g->is_library || g->is_const) ? 1 : 0;
    }
    NativeSafetyGoRaceRequest req = {
        .global_count = program->globals.count,
        .go_write = gw,
        .go_read = gr,
        .main_write_after_go = mw,
        .is_exempt = ex,
        .out_global_races = races,
    };
    rzc_safety_go_check_races(&req);
    for (int i = 0; i < program->globals.count; i++) {
        if (races[i] != 0) {
            const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
            diagnostic_source_path = info[i].path != NULL ? info[i].path : g->source_path;
            compile_error(info[i].line > 0 ? info[i].line : g->line, info[i].col > 0 ? info[i].col : g->column,
                          "data race on shared global '%s' accessed concurrently without synchronization; use atomic_add/atomic_load or protect with a Mutex",
                          g->name);
        }
    }
    free(gw);
    free(gr);
    free(mw);
    free(ex);
    free(races);
#else
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (g->is_library || g->is_const) {
            continue;
        }
        if (info[i].go_write || (info[i].go_read && info[i].main_write_after_go)) {
            diagnostic_source_path = info[i].path != NULL ? info[i].path : g->source_path;
            compile_error(info[i].line > 0 ? info[i].line : g->line, info[i].col > 0 ? info[i].col : g->column,
                          "data race on shared global '%s' accessed concurrently without synchronization; use atomic_add/atomic_load or protect with a Mutex",
                          g->name);
        }
    }
#endif
    diagnostic_source_path = prev_path;
    free(concurrent);
    free(info);
}
