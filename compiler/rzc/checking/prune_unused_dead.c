#include "checking/prune_unused_internal.h"

#include "common/diagnostics.h"

static bool is_terminating_stmt(const Statement *stmt) {
    return stmt != NULL &&
           (stmt->kind == STATEMENT_RETURN || stmt->kind == STATEMENT_BREAK || stmt->kind == STATEMENT_CONTINUE);
}

static const char *terminator_name(const Statement *stmt) {
    if (stmt->kind == STATEMENT_RETURN) {
        return "return";
    }
    return stmt->kind == STATEMENT_BREAK ? "break" : "continue";
}

void prune_unused_unreachable_and_self_assign(const Function *function, Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK: {
            for (int i = 0; i < stmt->block.count; i++) {
                Statement *child = LIST_AT(stmt->block, Statement, i);
                prune_unused_unreachable_and_self_assign(function, child);
                if (is_terminating_stmt(child) && i + 1 < stmt->block.count) {
                    Statement *dead = LIST_AT(stmt->block, Statement, i + 1);
                    if (!function->is_library && dead->kind != STATEMENT_BLOCK) {
                        compile_warning(dead->line, dead->column,
                                        "unreachable code after '%s'; stripped dead statements from compiled output",
                                        terminator_name(child));
                    }
                    stmt->block.count = i + 1;
                    break;
                }
            }
            return;
        }
        case STATEMENT_ASSIGNMENT:
            if (stmt->assignment.operator == OP_ASSIGN &&
                stmt->assignment.target != NULL && stmt->assignment.value != NULL &&
                stmt->assignment.target->kind == EXPRESSION_NAME &&
                stmt->assignment.value->kind == EXPRESSION_NAME &&
                stmt->assignment.target->name.symbol != NULL &&
                stmt->assignment.target->name.symbol == stmt->assignment.value->name.symbol &&
                stmt->assignment.target->name.symbol->name != NULL &&
                stmt->assignment.target->name.symbol->name[0] != '@') {
                if (!function->is_library) {
                    compile_warning(stmt->line, stmt->column,
                                    "self-assignment to '%s' has no effect; stripped no-op statement",
                                    stmt->assignment.target->name.symbol->name);
                }
                stmt->kind = STATEMENT_BLOCK;
                stmt->block = (PointerList){0};
            }
            return;
        case STATEMENT_IF:
            prune_unused_unreachable_and_self_assign(function, stmt->if_statement.then_branch);
            prune_unused_unreachable_and_self_assign(function, stmt->if_statement.else_branch);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            prune_unused_unreachable_and_self_assign(function, stmt->while_statement.body);
            return;
        case STATEMENT_FOR:
            prune_unused_unreachable_and_self_assign(function, stmt->for_statement.body);
            return;
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                prune_unused_unreachable_and_self_assign(function, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body);
            }
            return;
        default:
            return;
    }
}

bool prune_unused_strip_dead_declarations(Statement *stmt) {
    if (stmt == NULL) {
        return false;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                prune_unused_strip_dead_declarations(LIST_AT(stmt->block, Statement, i));
            }
            return true;
        case STATEMENT_DECLARATION: {
            Symbol *sym = stmt->declaration.symbol;
            if (sym == NULL || !sym->is_dead) {
                return false;
            }
            Expression *init = stmt->declaration.initial;
            if (init == NULL || prune_unused_is_pure_expression(init)) {
                stmt->kind = STATEMENT_BLOCK;
                stmt->block = (PointerList){0};
                return true;
            }
            if (init->kind == EXPRESSION_CALL) {
                stmt->kind = STATEMENT_CALL;
                stmt->call = init;
                return true;
            }
            sym->is_dead = false;
            return false;
        }
        case STATEMENT_IF:
            prune_unused_strip_dead_declarations(stmt->if_statement.then_branch);
            prune_unused_strip_dead_declarations(stmt->if_statement.else_branch);
            return true;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            prune_unused_strip_dead_declarations(stmt->while_statement.body);
            return true;
        case STATEMENT_FOR:
            prune_unused_strip_dead_declarations(stmt->for_statement.body);
            return true;
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                prune_unused_strip_dead_declarations(LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body);
            }
            return true;
        default:
            return false;
    }
}

int prune_unused_classify_declaration(const Statement *stmt, const Symbol *sym) {
    if (stmt == NULL) {
        return 0;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                int r = prune_unused_classify_declaration(LIST_AT(stmt->block, Statement, i), sym);
                if (r != 0) {
                    return r;
                }
            }
            return 0;
        case STATEMENT_DECLARATION:
            if (stmt->declaration.symbol != sym) {
                return 0;
            }
            if (stmt->declaration.initial == NULL || prune_unused_is_pure_expression(stmt->declaration.initial)) {
                return 1;
            }
            return stmt->declaration.initial->kind == EXPRESSION_CALL ? 2 : 0;
        case STATEMENT_IF: {
            int r = prune_unused_classify_declaration(stmt->if_statement.then_branch, sym);
            return r != 0 ? r : prune_unused_classify_declaration(stmt->if_statement.else_branch, sym);
        }
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return prune_unused_classify_declaration(stmt->while_statement.body, sym);
        case STATEMENT_FOR:
            return prune_unused_classify_declaration(stmt->for_statement.body, sym);
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                int r = prune_unused_classify_declaration(LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, sym);
                if (r != 0) {
                    return r;
                }
            }
            return 0;
        default:
            return 0;
    }
}
