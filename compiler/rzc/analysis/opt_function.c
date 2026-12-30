#include "analysis/inline_internal.h"

static void opt_stmt(OptEnv *env, Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                opt_stmt(env, LIST_AT(stmt->block, Statement, i));
            }
            return;
        case STATEMENT_DECLARATION: {
            if (stmt->declaration.initial != NULL) {
                stmt->declaration.initial = opt_simplify_expr(env, stmt->declaration.initial);
            }
            const Symbol *sym = stmt->declaration.symbol;
            if (sym != NULL && stmt->declaration.initial != NULL &&
                (is_integer(sym->type) || sym->type == TYPE_BOOL)) {
                const Expression *v = stmt->declaration.initial;
                if (v->kind == EXPRESSION_INT && !v->int_literal.too_large) {
                    opt_env_set_const(env, sym, v->int_literal.value);
                } else if (v->kind == EXPRESSION_NAME && v->name.symbol != NULL) {
                    opt_env_set_copy(env, sym, v->name.symbol);
                } else {
                    opt_env_kill(env, sym);
                    opt_env_record_cse(env, sym, v);
                }
            }
            return;
        }
        case STATEMENT_ASSIGNMENT: {
            stmt->assignment.value = opt_simplify_expr(env, stmt->assignment.value);
            if (stmt->assignment.target != NULL && stmt->assignment.target->kind == EXPRESSION_NAME) {
                const Symbol *sym = stmt->assignment.target->name.symbol;
                if (stmt->assignment.operator == OP_ASSIGN && sym != NULL &&
                    (is_integer(sym->type) || sym->type == TYPE_BOOL)) {
                    const Expression *v = stmt->assignment.value;
                    if (v->kind == EXPRESSION_INT && !v->int_literal.too_large) {
                        opt_env_set_const(env, sym, v->int_literal.value);
                        return;
                    }
                    if (v->kind == EXPRESSION_NAME && v->name.symbol != NULL) {
                        opt_env_set_copy(env, sym, v->name.symbol);
                        return;
                    }
                }
                opt_env_kill(env, sym);
                if (stmt->assignment.operator == OP_ASSIGN) {
                    opt_env_record_cse(env, sym, stmt->assignment.value);
                }
            } else {
                opt_simplify_expr(env, stmt->assignment.target);
            }
            return;
        }
        case STATEMENT_INCREMENT:
            if (stmt->increment.target != NULL && stmt->increment.target->kind == EXPRESSION_NAME) {
                opt_env_kill(env, stmt->increment.target->name.symbol);
            }
            return;
        case STATEMENT_IF: {
            stmt->if_statement.condition = opt_simplify_expr(env, stmt->if_statement.condition);
            const Expression *cond = stmt->if_statement.condition;
            if (cond != NULL && cond->kind == EXPRESSION_INT && !cond->int_literal.too_large) {
                Statement *chosen = cond->int_literal.value != 0 ? stmt->if_statement.then_branch
                                                                 : stmt->if_statement.else_branch;
                if (chosen != NULL) {
                    *stmt = *chosen;
                    opt_stmt(env, stmt);
                } else {
                    stmt->kind = STATEMENT_BLOCK;
                    stmt->block = (PointerList){0};
                }
                return;
            }
            OptEnv then_env = *env;
            OptEnv else_env = *env;
            opt_stmt(&then_env, stmt->if_statement.then_branch);
            opt_stmt(&else_env, stmt->if_statement.else_branch);
            opt_env_kill_written(env, stmt->if_statement.then_branch);
            opt_env_kill_written(env, stmt->if_statement.else_branch);
            return;
        }
        case STATEMENT_WHILE:
        case STATEMENT_DO: {
            opt_env_kill_written(env, stmt->while_statement.body);
            OptEnv loop_env = *env;
            stmt->while_statement.condition = opt_simplify_expr(&loop_env, stmt->while_statement.condition);
            opt_stmt(&loop_env, stmt->while_statement.body);
            opt_env_kill_written(env, stmt->while_statement.body);
            return;
        }
        case STATEMENT_FOR: {
            opt_stmt(env, stmt->for_statement.initial);
            opt_env_kill_written(env, stmt->for_statement.step);
            opt_env_kill_written(env, stmt->for_statement.body);
            OptEnv loop_env = *env;
            stmt->for_statement.condition = opt_simplify_expr(&loop_env, stmt->for_statement.condition);
            opt_stmt(&loop_env, stmt->for_statement.body);
            opt_stmt(&loop_env, stmt->for_statement.step);
            opt_env_kill_written(env, stmt->for_statement.body);
            opt_env_kill_written(env, stmt->for_statement.step);
            return;
        }
        case STATEMENT_SWITCH: {
            stmt->switch_statement.value = opt_simplify_expr(env, stmt->switch_statement.value);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                OptEnv case_env = *env;
                opt_stmt(&case_env, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body);
            }
            opt_env_kill_written(env, stmt);
            return;
        }
        case STATEMENT_RETURN:
            stmt->return_value = opt_simplify_expr(env, stmt->return_value);
            return;
        case STATEMENT_CALL:
            stmt->call = opt_simplify_expr(env, stmt->call);
            return;
        default:
            return;
    }
}

void opt_function_body(Function *function, const IpaTable *ipa, TargetCPU cpu) {
    if (function == NULL || function->body == NULL || function->extern_dll != NULL || contains_asm(function->body)) {
        return;
    }
    OptEnv env = {.ipa = ipa, .cpu = cpu};
    opt_stmt(&env, function->body);
}

void optimize_program(Program *program) {
    if (program == NULL || !program->optimize) {
        return;
    }
    pack_internal_structs(program);
    IpaTable *ipa = ipa_build(program);
    int id_counter = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < program->functions.count; i++) {
            Function *fn = LIST_AT(program->functions, Function, i);
            if (fn->body_checked && fn->body != NULL && fn->extern_dll == NULL) {
                inline_function_calls(fn, ipa, &id_counter);
                opt_function_body(fn, ipa, program->cpu);
                opt_dse_and_licm(fn, ipa);
            }
        }
        if (pass == 0) {
            ipa = ipa_build(program);
        }
    }
    escape_alloc_program(program, ipa);
}
