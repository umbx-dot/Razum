#include "codegen/codegen.h"

#include <string.h>

static Statement *single_assignment(Statement *statement) {
    if (statement != NULL && statement->kind == STATEMENT_BLOCK && statement->block.count == 1) {
        statement = LIST_AT(statement->block, Statement, 0);
    }
    if (statement == NULL || statement->kind != STATEMENT_ASSIGNMENT || statement->assignment.operator != OP_ASSIGN ||
        statement->assignment.target->kind != EXPRESSION_NAME) {
        return NULL;
    }
    return statement;
}

static bool cheap(const Expression *expression, int *cost) {
    if (expression->kind == EXPRESSION_INT) {
        return true;
    }
    if (expression->kind == EXPRESSION_NAME) {
        return !is_floating(expression->type) && expression->name.symbol->register_name != NULL;
    }
    if (expression->kind != EXPRESSION_BINARY || (expression->type != TYPE_LONG && expression->type != TYPE_ULONG) ||
        ++*cost > 4) {
        return false;
    }
    Operator op = expression->binary.operator;
    const Expression *right = expression->binary.right;
    return (integer_arithmetic_instruction(op) != NULL || (is_shift(op) && right->kind == EXPRESSION_INT)) &&
           cheap(expression->binary.left, cost) && cheap(right, cost);
}

static const char *compare_code(Operator operator, bool is_unsigned) {
    static const char *const UNSIGNED_CODES[] = {
        [OP_EQUAL] = "e", [OP_NOT_EQUAL] = "ne", [OP_LESS] = "b",
        [OP_LESS_EQUAL] = "be", [OP_GREATER] = "a", [OP_GREATER_EQUAL] = "ae",
    };
    static const char *const SIGNED_CODES[] = {
        [OP_EQUAL] = "e", [OP_NOT_EQUAL] = "ne", [OP_LESS] = "l",
        [OP_LESS_EQUAL] = "le", [OP_GREATER] = "g", [OP_GREATER_EQUAL] = "ge",
    };
    return is_unsigned ? UNSIGNED_CODES[operator] : SIGNED_CODES[operator];
}

static bool emit_branchless_increment(FunctionContext *context, Statement *statement) {
    if (statement->if_statement.else_branch != NULL) {
        return false;
    }
    Statement *body = statement->if_statement.then_branch;
    if (body != NULL && body->kind == STATEMENT_BLOCK && body->block.count == 1) {
        body = LIST_AT(body->block, Statement, 0);
    }
    if (body == NULL || body->kind != STATEMENT_INCREMENT || body->increment.target->kind != EXPRESSION_NAME) {
        return false;
    }
    const Symbol *target = body->increment.target->name.symbol;
    if (target->register_name == NULL || (target->type != TYPE_LONG && target->type != TYPE_ULONG)) {
        return false;
    }
    const Expression *condition = statement->if_statement.condition;
    if (condition->kind != EXPRESSION_BINARY || condition->binary.operator < OP_EQUAL ||
        condition->binary.operator > OP_GREATER_EQUAL || is_floating(condition->binary.operation)) {
        return false;
    }
    const Expression *left = condition->binary.left;
    const Expression *right = condition->binary.right;
    Operator op = condition->binary.operator;
    const char *update = body->increment.is_increment ? "add" : "sub";
    char place[OPERAND_SIZE];
    Operand operand;
    if (left->kind == EXPRESSION_INDEX && place_text_in(context, left, place, sizeof place)) {
        if ((op == OP_EQUAL || op == OP_NOT_EQUAL) && right->kind == EXPRESSION_INT &&
            (left->type == TYPE_BYTE || left->type == TYPE_CHAR || left->type == TYPE_SBYTE)) {
            int64_t val = right->int_literal.value;
            bool ok = left->type == TYPE_SBYTE ? (val >= -128 && val <= 127) : (val >= 0 && val <= 255);
            if (ok) {
                emit_source_comment(context, body->line);
                emit(context, "cmp byte [%s], %d", place, (int)val);
                emit(context, "set%s al", op == OP_EQUAL ? "e" : "ne");
                emit(context, "movzx eax, al");
                emit(context, "%s %s, rax", update, target->register_name);
                return true;
            }
        }
        if ((left->type == TYPE_LONG || left->type == TYPE_ULONG) && int_operand(right, &operand) &&
            operand.text[0] != 'q') {
            emit_source_comment(context, body->line);
            emit(context, "cmp qword [%s], %s", place, operand.text);
            emit(context, "set%s al", compare_code(op, condition->binary.operation == TYPE_ULONG));
            emit(context, "movzx eax, al");
            emit(context, "%s %s, rax", update, target->register_name);
            return true;
        }
    }
    if (left->kind == EXPRESSION_NAME && left->name.symbol->register_name != NULL && int_operand(right, &operand)) {
        emit_source_comment(context, body->line);
        emit(context, "cmp %s, %s", left->name.symbol->register_name, operand.text);
        emit(context, "set%s al", compare_code(op, condition->binary.operation == TYPE_ULONG));
        emit(context, "movzx eax, al");
        emit(context, "%s %s, rax", update, target->register_name);
        return true;
    }
    return false;
}

static bool is_shift_right_one(const Expression *expression, const Symbol *target) {
    return expression->kind == EXPRESSION_BINARY &&
           expression->binary.operator == OP_SHIFT_RIGHT &&
           expression->type == target->type &&
           expression->binary.left->kind == EXPRESSION_NAME &&
           expression->binary.left->name.symbol == target &&
           expression->binary.right->kind == EXPRESSION_INT &&
           expression->binary.right->int_literal.value == 1;
}

bool emit_mask_select(FunctionContext *context, Statement *statement) {
    if (emit_branchless_increment(context, statement)) {
        return true;
    }
    Statement *yes = single_assignment(statement->if_statement.then_branch);
    Statement *no = single_assignment(statement->if_statement.else_branch);
    const Expression *condition = statement->if_statement.condition;
    const char *value;
    Operand mask;
    if (yes == NULL || no == NULL || !mask_test_operands(condition, &value, &mask)) {
        return false;
    }
    const Symbol *target = yes->assignment.target->name.symbol;
    if (target != no->assignment.target->name.symbol || target->register_name == NULL ||
        (target->type != TYPE_LONG && target->type != TYPE_ULONG)) {
        return false;
    }
    int cost = 0;
    if (!cheap(yes->assignment.value, &cost) || !cheap(no->assignment.value, &cost)) {
        return false;
    }
    if (strcmp(value, target->register_name) == 0 && strcmp(mask.text, "1") == 0) {
        bool yes_shift = is_shift_right_one(yes->assignment.value, target);
        bool no_shift = !yes_shift && is_shift_right_one(no->assignment.value, target);
        if (yes_shift || no_shift) {
            const Statement *other = yes_shift ? no : yes;
            bool shift_on_even = (condition->binary.operator == OP_EQUAL) == yes_shift;
            emit_source_comment(context, other->line);
            emit_wide_tree(context, other->assignment.value, "rax");
            emit(context, "mov rcx, %s", target->register_name);
            emit(context, "%s %s, 1", target->type == TYPE_ULONG ? "shr" : "sar", target->register_name);
            emit(context, "test rcx, 1");
            emit(context, "cmov%s %s, rax", shift_on_even ? "nz" : "z", target->register_name);
            return true;
        }
    }
    emit_source_comment(context, yes->line);
    emit_wide_tree(context, yes->assignment.value, "rcx");
    emit_source_comment(context, no->line);
    emit_wide_tree(context, no->assignment.value, "rax");
    emit(context, "test %s, %s", value, mask.text);
    emit(context, "mov %s, rax", target->register_name);
    emit(context, "cmov%s %s, rcx", condition->binary.operator == OP_EQUAL ? "z" : "nz", target->register_name);
    return true;
}
