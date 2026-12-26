#include "checking/check_nil_internal.h"

#include "common/arena.h"
#include "common/diagnostics.h"

static NilFlow check_nil_stmt(const NilContext *ctx, NilFlow flow, const Statement *stmt) {
    if (stmt == NULL || !flow.reachable) {
        return flow;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count && flow.reachable; i++) {
                flow = check_nil_stmt(ctx, flow, LIST_AT(stmt->block, Statement, i));
            }
            return flow;
        case STATEMENT_DECLARATION: {
            check_nil_expr(ctx, flow, stmt->declaration.initial);
            int slot = check_nil_symbol_slot(ctx, stmt->declaration.symbol);
            if (slot >= 0) {
                if (stmt->declaration.initial == NULL || check_nil_is_nil_literal(stmt->declaration.initial)) {
                    flow.states[slot] = NIL_NULL;
                } else if (check_nil_is_non_nil_expr(ctx, flow, stmt->declaration.initial)) {
                    flow.states[slot] = NIL_NON_NULL;
                } else {
                    flow.states[slot] = NIL_MAYBE;
                }
            }
            return flow;
        }
        case STATEMENT_ASSIGNMENT: {
            check_nil_expr(ctx, flow, stmt->assignment.target);
            check_nil_expr(ctx, flow, stmt->assignment.value);
            if (stmt->assignment.target->kind == EXPRESSION_NAME) {
                int slot = check_nil_symbol_slot(ctx, stmt->assignment.target->name.symbol);
                if (slot >= 0) {
                    if (check_nil_is_nil_literal(stmt->assignment.value)) {
                        flow.states[slot] = NIL_NULL;
                    } else if (check_nil_is_non_nil_expr(ctx, flow, stmt->assignment.value)) {
                        flow.states[slot] = NIL_NON_NULL;
                    } else {
                        flow.states[slot] = NIL_MAYBE;
                    }
                }
            }
            return flow;
        }
        case STATEMENT_INCREMENT:
            check_nil_expr(ctx, flow, stmt->increment.target);
            return flow;
        case STATEMENT_IF: {
            check_nil_expr(ctx, flow, stmt->if_statement.condition);
            NilFlow t = check_nil_copy_flow(ctx, flow);
            NilFlow f = check_nil_copy_flow(ctx, flow);
            check_nil_refine_condition(ctx, stmt->if_statement.condition, &t, &f);
            NilFlow after_t = check_nil_stmt(ctx, t, stmt->if_statement.then_branch);
            NilFlow after_f = stmt->if_statement.else_branch != NULL
                ? check_nil_stmt(ctx, f, stmt->if_statement.else_branch) : f;
            return check_nil_join_flow(ctx, after_t, after_f);
        }
        case STATEMENT_WHILE:
        case STATEMENT_DO: {
            NilFlow loop_entry = check_nil_copy_flow(ctx, flow);
            for (int i = 0; i < ctx->count; i++) {
                loop_entry.states[i] = NIL_MAYBE;
            }
            check_nil_expr(ctx, loop_entry, stmt->while_statement.condition);
            NilFlow body_in = check_nil_copy_flow(ctx, loop_entry);
            NilFlow exit_in = check_nil_copy_flow(ctx, loop_entry);
            check_nil_refine_condition(ctx, stmt->while_statement.condition, &body_in, &exit_in);
            check_nil_stmt(ctx, body_in, stmt->while_statement.body);
            return exit_in;
        }
        case STATEMENT_FOR: {
            flow = check_nil_stmt(ctx, flow, stmt->for_statement.initial);
            NilFlow loop_entry = check_nil_copy_flow(ctx, flow);
            for (int i = 0; i < ctx->count; i++) {
                loop_entry.states[i] = NIL_MAYBE;
            }
            check_nil_expr(ctx, loop_entry, stmt->for_statement.condition);
            NilFlow body_in = check_nil_copy_flow(ctx, loop_entry);
            NilFlow exit_in = check_nil_copy_flow(ctx, loop_entry);
            check_nil_refine_condition(ctx, stmt->for_statement.condition, &body_in, &exit_in);
            check_nil_stmt(ctx, body_in, stmt->for_statement.body);
            check_nil_stmt(ctx, loop_entry, stmt->for_statement.step);
            return exit_in;
        }
        case STATEMENT_SWITCH: {
            check_nil_expr(ctx, flow, stmt->switch_statement.value);
            NilFlow joined = {.reachable = false};
            bool has_default = false;
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                const SwitchCase *entry = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
                has_default |= entry->is_default;
                NilFlow branch = check_nil_stmt(ctx, check_nil_copy_flow(ctx, flow), entry->body);
                joined = check_nil_join_flow(ctx, joined, branch);
            }
            return has_default ? joined : check_nil_join_flow(ctx, joined, flow);
        }
        case STATEMENT_CALL:
            check_nil_expr(ctx, flow, stmt->call);
            return flow;
        case STATEMENT_RETURN:
            check_nil_expr(ctx, flow, stmt->return_value);
            if (ctx->function->return_shape != NULL && ctx->function->return_shape->kind == TYPE_POINTER &&
                !ctx->function->return_shape->nullable) {
                check_nil_require_non_nil(ctx, flow, stmt->return_value, "return");
            }
            return (NilFlow){.reachable = false};
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE:
            return (NilFlow){.reachable = false};
        default:
            return flow;
    }
}

static void check_nil_function(void *data) {
    const Function *function = data;
    diagnostic_source_path = function->source_path;
    int nullable_count = 0;
    for (int i = 0; i < function->declared.count; i++) {
        const Symbol *sym = LIST_AT(function->declared, Symbol, i);
        if (sym->shape != NULL && sym->shape->kind == TYPE_POINTER && sym->shape->nullable) {
            nullable_count++;
        }
    }
    if (nullable_count == 0) {
        return;
    }
    NilContext ctx = {.function = function, .symbols = arena_alloc((size_t)nullable_count * sizeof *ctx.symbols)};
    for (int i = 0; i < function->declared.count; i++) {
        const Symbol *sym = LIST_AT(function->declared, Symbol, i);
        if (sym->shape != NULL && sym->shape->kind == TYPE_POINTER && sym->shape->nullable) {
            ctx.symbols[ctx.count++] = sym;
        }
    }
    NilFlow start = {.states = arena_alloc((size_t)ctx.count * sizeof *start.states), .reachable = true};
    check_nil_stmt(&ctx, start, function->body);
}

void check_nil_safety(const Program *program) {
    for (int i = 0; i < program->functions.count; i++) {
        Function *function = LIST_AT(program->functions, Function, i);
        if (function->body != NULL && function->body_checked && function->extern_dll == NULL) {
            diagnostic_try(check_nil_function, function);
        }
    }
}
