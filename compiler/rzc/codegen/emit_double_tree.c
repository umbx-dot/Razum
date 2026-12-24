#include "codegen/codegen.h"

#include <stdio.h>
#include <string.h>

static const char *const SCRATCH[] = {"xmm2", "xmm3", "xmm4", "xmm5"};

static bool is_sqrt_call(const Expression *expression) {
    return expression->kind == EXPRESSION_CALL && expression->call.target != NULL &&
           expression->call.target->is_library && expression->call.target->source_path != NULL &&
           strcmp(expression->call.target->source_path, "<rzc>/libraries/math/real/sqrt.rz") == 0 &&
           expression->call.arguments.count == 1;
}

static bool tree_leaf_operand(const FunctionContext *context, const Expression *expression, Operand *operand) {
    if (double_operand(context->program, expression, operand)) {
        return true;
    }
    char place[OPERAND_SIZE - 8];
    if (expression->type == TYPE_DOUBLE && expression->kind == EXPRESSION_INDEX &&
        place_text_in(context, expression, place, sizeof place)) {
        operand->is_address = false;
        snprintf(operand->text, sizeof operand->text, "qword [%s]", place);
        return true;
    }
    return false;
}

static bool is_leaf(const FunctionContext *context, const Expression *expression) {
    if (expression->type != TYPE_DOUBLE) {
        return false;
    }
    if (expression->kind == EXPRESSION_DOUBLE || expression->kind == EXPRESSION_NAME) {
        return true;
    }
    char place[OPERAND_SIZE - 8];
    return expression->kind == EXPRESSION_INDEX && place_text_in(context, expression, place, sizeof place);
}

static bool fits(const FunctionContext *context, const Expression *expression, int depth) {
    if (is_leaf(context, expression)) {
        return true;
    }
    if (is_sqrt_call(expression)) {
        return fits(context, LIST_AT(expression->call.arguments, Expression, 0), depth);
    }
    if (expression->type != TYPE_DOUBLE || expression->kind != EXPRESSION_BINARY ||
        expression->binary.operator < OP_ADD || expression->binary.operator > OP_DIVIDE) {
        return false;
    }
    const Expression *right = expression->binary.right;
    return fits(context, expression->binary.left, depth) &&
           (is_leaf(context, right) || (depth < (int)(sizeof SCRATCH / sizeof SCRATCH[0]) && fits(context, right, depth + 1)));
}

static void emit_tree(FunctionContext *context, Expression *expression, const char *target, int depth) {
    Operand operand;
    const char *cached = cached_double_product(context, expression);
    if (cached != NULL) {
        emit(context, "movapd %s, %s", target, cached);
        return;
    }
    if (tree_leaf_operand(context, expression, &operand)) {
        if (strcmp(target, operand.text) != 0) {
            emit(context, "movsd %s, %s", target, operand.text);
        }
        return;
    }
    if (is_sqrt_call(expression)) {
        Expression *argument = LIST_AT(expression->call.arguments, Expression, 0);
        if (tree_leaf_operand(context, argument, &operand)) {
            emit(context, "sqrtsd %s, %s", target, operand.text);
        } else {
            emit_tree(context, argument, target, depth);
            emit(context, "sqrtsd %s, %s", target, target);
        }
        return;
    }
    Expression *left = expression->binary.left;
    Expression *right = expression->binary.right;
    const char *instruction = double_arithmetic_instruction(expression->binary.operator);
    const char *left_cached = cached_double_product(context, left);
    if (context->program->zen3) {
        const char *left_register = left->kind == EXPRESSION_NAME ? left->name.symbol->register_name : left_cached;
        if (left_register != NULL) {
            const char *right_cached = cached_double_product(context, right);
            if (right_cached != NULL || tree_leaf_operand(context, right, &operand)) {
                emit(context, "v%s %s, %s, %s", instruction, target, left_register,
                     right_cached != NULL ? right_cached : operand.text);
                return;
            }
        }
    }
    emit_tree(context, left, target, depth);
    cached = cached_double_product(context, right);
    if (cached != NULL) {
        emit(context, "%s %s, %s", instruction, target, cached);
    } else if (tree_leaf_operand(context, right, &operand)) {
        emit(context, "%s %s, %s", instruction, target, operand.text);
    } else {
        const char *scratch = SCRATCH[depth];
        emit_tree(context, right, scratch, depth + 1);
        emit(context, "%s %s, %s", instruction, target, scratch);
    }
}

bool emit_double_tree(FunctionContext *context, Expression *expression, const char *target) {
    if (!double_tree_fits(context, expression)) {
        return false;
    }
    emit_tree(context, expression, target, 0);
    return true;
}

bool double_tree_fits(const FunctionContext *context, const Expression *expression) {
    return fits(context, expression, 0);
}

static bool reads_symbol(const Expression *expression, const Symbol *symbol) {
    if (expression->kind == EXPRESSION_NAME) {
        return expression->name.symbol == symbol;
    }
    if (is_sqrt_call(expression)) {
        return reads_symbol(LIST_AT(expression->call.arguments, Expression, 0), symbol);
    }
    return expression->kind == EXPRESSION_BINARY &&
           (reads_symbol(expression->binary.left, symbol) || reads_symbol(expression->binary.right, symbol));
}

bool emit_double_tree_to_symbol(FunctionContext *context, Expression *expression, const Symbol *target) {
    if (target->type != TYPE_DOUBLE || target->register_name == NULL ||
        !double_tree_fits(context, expression) || reads_symbol(expression, target)) {
        return false;
    }
    emit_tree(context, expression, target->register_name, 0);
    return true;
}
