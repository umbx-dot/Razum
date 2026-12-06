#include "dump_syntax.h"

static void dump_for(const Statement *statement) {
    dump_string(statement->for_statement.element_name);
    dump_string(statement->for_statement.index_name);
    dump_statement(statement->for_statement.initial);
    dump_expression(statement->for_statement.condition);
    dump_statement(statement->for_statement.step);
    dump_expression(statement->for_statement.iterable);
    dump_statement(statement->for_statement.body);
}

void dump_statement(const Statement *statement) {
    if (statement == NULL) {
        printf(" -");
        return;
    }
    printf(" (s%d@%d:%d", statement->kind, statement->line, statement->column);
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            printf(" %d", statement->is_unsafe);
            for (int i = 0; i < statement->block.count; i++) {
                dump_statement(LIST_AT(statement->block, Statement, i));
            }
            break;
        case STATEMENT_DECLARATION:
            printf(" %d %d %d %d", statement->declaration.type, statement->declaration.is_const,
                   statement->declaration.inferred, statement->declaration.is_readonly);
            dump_string(statement->declaration.name);
            dump_shape(statement->declaration.shape);
            dump_expression(statement->declaration.initial);
            break;
        case STATEMENT_ASSIGNMENT:
            printf(" %d", statement->assignment.operator);
            dump_expression(statement->assignment.target);
            dump_expression(statement->assignment.value);
            break;
        case STATEMENT_INCREMENT:
            printf(" %d", statement->increment.is_increment);
            dump_expression(statement->increment.target);
            break;
        case STATEMENT_IF:
            dump_expression(statement->if_statement.condition);
            dump_statement(statement->if_statement.then_branch);
            dump_statement(statement->if_statement.else_branch);
            break;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            dump_expression(statement->while_statement.condition);
            dump_statement(statement->while_statement.body);
            break;
        case STATEMENT_FOR:
            dump_for(statement);
            break;
        case STATEMENT_RETURN:
            dump_expression(statement->return_value);
            break;
        case STATEMENT_CALL:
            dump_expression(statement->call);
            break;
        case STATEMENT_ASM:
            dump_string(statement->asm_text);
            break;
        case STATEMENT_SWITCH:
            dump_expression(statement->switch_statement.value);
            for (int i = 0; i < statement->switch_statement.cases.count; i++) {
                const SwitchCase *branch = LIST_AT(statement->switch_statement.cases, SwitchCase, i);
                printf(" (case@%d:%d %d", branch->line, branch->column, branch->is_default);
                for (int v = 0; v < branch->values.count; v++) {
                    dump_expression(LIST_AT(branch->values, Expression, v));
                }
                dump_statement(branch->body);
                printf(")");
            }
            break;
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE:
            break;
    }
    printf(")");
}
