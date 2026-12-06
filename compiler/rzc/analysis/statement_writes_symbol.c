#include "analysis/analysis.h"

bool statement_writes_symbol(const Statement *statement, const Symbol *symbol) {
    if (statement == NULL) {
        return false;
    }
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < statement->block.count; i++) {
                if (statement_writes_symbol(LIST_AT(statement->block, Statement, i), symbol)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_DECLARATION:
            return statement->declaration.symbol == symbol;
        case STATEMENT_ASSIGNMENT: {
            const Expression *target = statement->assignment.target;
            return target->kind == EXPRESSION_NAME && target->name.symbol == symbol;
        }
        case STATEMENT_INCREMENT: {
            const Expression *target = statement->increment.target;
            return target->kind == EXPRESSION_NAME && target->name.symbol == symbol;
        }
        case STATEMENT_IF:
            return statement_writes_symbol(statement->if_statement.then_branch, symbol) ||
                   statement_writes_symbol(statement->if_statement.else_branch, symbol);
        case STATEMENT_FOR:
            return statement_writes_symbol(statement->for_statement.initial, symbol) ||
                   statement_writes_symbol(statement->for_statement.step, symbol) ||
                   statement_writes_symbol(statement->for_statement.body, symbol);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return statement_writes_symbol(statement->while_statement.body, symbol);
        case STATEMENT_SWITCH:
            for (int i = 0; i < statement->switch_statement.cases.count; i++) {
                if (statement_writes_symbol(LIST_AT(statement->switch_statement.cases, SwitchCase, i)->body, symbol)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_ASM:
            return true;
        default:
            return false;
    }
}
