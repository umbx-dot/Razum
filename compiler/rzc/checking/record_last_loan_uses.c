#include "checking/ownership.h"

#include "analysis/analysis.h"

static void record_symbol(Symbol *symbol, int order) {
    if (symbol == NULL || symbol->kind != SYMBOL_LOCAL || symbol->scope_depth != 0) {
        return;
    }
    PointerMode mode = pointer_mode(symbol->shape);
    if (mode == POINTER_SHARED || mode == POINTER_EXCLUSIVE) {
        symbol->last_loan_use = order;
    }
}

static void record_expression(const Expression *value, int order) {
    if (value == NULL) {
        return;
    }
    switch (value->kind) {
        case EXPRESSION_NAME:
            record_symbol(value->name.symbol, order);
            return;
        case EXPRESSION_CALL:
            record_expression(value->call.callee, order);
            for (int index = 0; index < value->call.arguments.count; index++) {
                record_expression(LIST_AT(value->call.arguments, Expression, index), order);
            }
            return;
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
        case EXPRESSION_DEREF:
            record_expression(value->unary.operand, order);
            return;
        case EXPRESSION_BINARY:
            record_expression(value->binary.left, order);
            record_expression(value->binary.right, order);
            return;
        case EXPRESSION_CAST:
            record_expression(value->cast.operand, order);
            return;
        case EXPRESSION_INDEX:
            record_expression(value->index.base, order);
            record_expression(value->index.index, order);
            return;
        case EXPRESSION_FIELD:
            record_expression(value->field.base, order);
            return;
        case EXPRESSION_LIST:
            for (int index = 0; index < value->list.count; index++) {
                record_expression(LIST_AT(value->list, Expression, index), order);
            }
            return;
        case EXPRESSION_CONDITIONAL:
            record_expression(value->conditional.condition, order);
            record_expression(value->conditional.when_true, order);
            record_expression(value->conditional.when_false, order);
            return;
        case EXPRESSION_NEW:
            record_expression(value->allocation.count, order);
            return;
        default:
            return;
    }
}

static void record_statement(const Statement *statement, int order) {
    if (statement == NULL) {
        return;
    }
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            for (int index = 0; index < statement->block.count; index++) {
                record_statement(LIST_AT(statement->block, Statement, index), order);
            }
            return;
        case STATEMENT_DECLARATION:
            record_symbol(statement->declaration.symbol, order);
            record_expression(statement->declaration.initial, order);
            return;
        case STATEMENT_ASSIGNMENT:
            record_expression(statement->assignment.target, order);
            record_expression(statement->assignment.value, order);
            return;
        case STATEMENT_INCREMENT:
            record_expression(statement->increment.target, order);
            return;
        case STATEMENT_IF:
            record_expression(statement->if_statement.condition, order);
            record_statement(statement->if_statement.then_branch, order);
            record_statement(statement->if_statement.else_branch, order);
            return;
        case STATEMENT_FOR:
            record_statement(statement->for_statement.initial, order);
            record_expression(statement->for_statement.condition, order);
            record_statement(statement->for_statement.step, order);
            record_statement(statement->for_statement.body, order);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            record_expression(statement->while_statement.condition, order);
            record_statement(statement->while_statement.body, order);
            return;
        case STATEMENT_SWITCH:
            record_expression(statement->switch_statement.value, order);
            for (int index = 0; index < statement->switch_statement.cases.count; index++) {
                record_statement(LIST_AT(statement->switch_statement.cases, SwitchCase, index)->body, order);
            }
            return;
        case STATEMENT_RETURN:
            record_expression(statement->return_value, order);
            return;
        case STATEMENT_CALL:
            record_expression(statement->call, order);
            return;
        default:
            return;
    }
}

void record_last_loan_uses(const Function *function) {
    if (contains_asm(function->body)) {
        return;
    }
    for (int index = 0; index < function->body->block.count; index++) {
        record_statement(LIST_AT(function->body->block, Statement, index), index + 1);
    }
}
