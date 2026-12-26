#include "codegen/packed_double_loop.h"

#include <stdint.h>

static const Symbol *name(const Expression *value) {
    return value != NULL && value->kind == EXPRESSION_NAME ? value->name.symbol : NULL;
}

static bool signed_int_type(ValueType type) {
    return type == TYPE_SBYTE || type == TYPE_SHORT || type == TYPE_INT || type == TYPE_LONG;
}

static bool integer_type(ValueType type) {
    return type == TYPE_INT || type == TYPE_LONG;
}

static const Expression *unwrap_int_cast(const Expression *value) {
    while (value != NULL && value->kind == EXPRESSION_CAST && signed_int_type(value->type)) {
        value = value->cast.operand;
    }
    return value;
}

static bool integer_value(const Expression *value, int64_t minimum) {
    value = unwrap_int_cast(value);
    if (value == NULL) {
        return false;
    }
    if (value->kind == EXPRESSION_INT) {
        return value->int_literal.value >= minimum && value->int_literal.value <= INT32_MAX && value->type != TYPE_ULONG;
    }
    const Symbol *symbol = name(value);
    return symbol != NULL && signed_int_type(symbol->type) && symbol->register_name != NULL;
}

static bool binary(const Expression *value, Operator operator) {
    return value != NULL && value->kind == EXPRESSION_BINARY && value->binary.operator == operator;
}

static bool increment(const Statement *statement, const Symbol *symbol) {
    return statement != NULL && statement->kind == STATEMENT_INCREMENT && statement->increment.is_increment &&
           name(statement->increment.target) == symbol;
}

static bool same_integer(const Expression *first, const Expression *second) {
    return first->kind == EXPRESSION_INT ? second->kind == EXPRESSION_INT &&
           first->int_literal.value == second->int_literal.value && second->type != TYPE_ULONG
           : name(first) != NULL && name(first) == name(second);
}

static bool initial_value(PackedDoubleLoop *loop, int variables_ready, const Expression *value,
                          int depth, int *budget) {
    if (value == NULL || depth > 6 || *budget <= 0) {
        return false;
    }
    --*budget;
    const Symbol *symbol = name(value);
    if (symbol != NULL) {
        if (symbol == loop->total || symbol->kind == SYMBOL_GLOBAL || symbol->address_taken || symbol->is_reference ||
            (symbol->type != TYPE_DOUBLE && !signed_int_type(symbol->type))) {
            return false;
        }
        for (int i = variables_ready; i < loop->variable_count; i++) {
            if (symbol == loop->variables[i].symbol) {
                return false;
            }
        }
        return true;
    }
    if (value->kind == EXPRESSION_CAST && value->type == TYPE_DOUBLE && value->cast.operand != NULL &&
        signed_int_type(value->cast.operand->type)) {
        return initial_value(loop, variables_ready, value->cast.operand, depth, budget);
    }
    if (value->kind == EXPRESSION_INT || value->kind == EXPRESSION_DOUBLE) {
        return value->type == TYPE_DOUBLE || integer_value(value, INT32_MIN);
    }
    if (value->type != TYPE_DOUBLE || value->kind != EXPRESSION_BINARY ||
        value->binary.operator < OP_ADD || value->binary.operator > OP_DIVIDE) {
        return false;
    }
    int registers = loop->variable_count + depth + 1;
    if (registers > loop->init_register_count) {
        loop->init_register_count = registers;
    }
    return initial_value(loop, variables_ready, value->binary.left, depth + 1, budget) &&
           initial_value(loop, variables_ready, value->binary.right, depth + 1, budget);
}

static const Symbol *counted_total(PackedDoubleLoop *loop, const Statement *statement,
                                   const Symbol *steps, const Expression *limit) {
    if (statement->kind == STATEMENT_ASSIGNMENT && statement->assignment.operator == OP_ADD &&
        statement->assignment.target->kind == EXPRESSION_NAME) {
        const Expression *value = statement->assignment.value;
        if (value->kind == EXPRESSION_CAST && (value->type == TYPE_LONG || value->type == TYPE_INT)) {
            value = value->cast.operand;
        }
        if (name(value) == steps) {
            const Symbol *total = name(statement->assignment.target);
            if (total != NULL && total->register_name != NULL &&
                (total->type == TYPE_LONG || total->type == TYPE_INT)) {
                loop->sum_steps = true;
                return total;
            }
        }
        return NULL;
    }
    if (statement->kind != STATEMENT_IF || statement->if_statement.else_branch != NULL) {
        return NULL;
    }
    const Expression *test = statement->if_statement.condition;
    if (!binary(test, OP_EQUAL) || name(test->binary.left) != steps || !same_integer(limit, test->binary.right)) {
        return NULL;
    }
    const Statement *count = statement->if_statement.then_branch;
    if (count->kind == STATEMENT_BLOCK && count->block.count == 1) {
        count = LIST_AT(count->block, Statement, 0);
    }
    if (count->kind != STATEMENT_INCREMENT || !count->increment.is_increment) {
        return NULL;
    }
    const Symbol *total = name(count->increment.target);
    return total != NULL && total->register_name != NULL &&
           (total->type == TYPE_LONG || total->type == TYPE_INT) ? total : NULL;
}

static bool is_break_if(const Statement *statement) {
    if (statement == NULL || statement->kind != STATEMENT_IF || statement->if_statement.else_branch != NULL) {
        return false;
    }
    const Statement *branch = statement->if_statement.then_branch;
    if (branch != NULL && branch->kind == STATEMENT_BLOCK && branch->block.count == 1) {
        branch = LIST_AT(branch->block, Statement, 0);
    }
    return branch != NULL && branch->kind == STATEMENT_BREAK;
}

bool plan_packed_double_loop(PackedDoubleLoop *loop, const Statement *statement) {
    Expression *condition = statement->for_statement.condition;
    const Statement *body = statement->for_statement.body;
    if (!binary(condition, OP_LESS) || body->kind != STATEMENT_BLOCK ||
        body->block.count < 4 || body->block.count > PACKED_DOUBLE_VARIABLES + 3) {
        return false;
    }
    loop->index = name(condition->binary.left);
    loop->bound = condition->binary.right;
    if (loop->index == NULL || !integer_type(loop->index->type) || loop->index->register_name == NULL ||
        !integer_value(loop->bound, INT32_MIN) || name(loop->bound) == loop->index ||
        !increment(statement->for_statement.step, loop->index)) {
        return false;
    }
    loop->variable_count = body->block.count - 3;
    loop->init_register_count = loop->variable_count;
    loop->value_count = loop->variable_count;
    for (int i = 0; i < loop->variable_count; i++) {
        const Statement *decl = LIST_AT(body->block, Statement, i);
        if (decl->kind != STATEMENT_DECLARATION || decl->declaration.type != TYPE_DOUBLE) {
            return false;
        }
        loop->variables[i] = (PackedDoubleVariable){decl->declaration.symbol, decl->declaration.initial, i};
    }
    const Statement *counter = LIST_AT(body->block, Statement, loop->variable_count);
    const Statement *repeat = LIST_AT(body->block, Statement, loop->variable_count + 1);
    const Expression *counter_init = counter->kind == STATEMENT_DECLARATION ? unwrap_int_cast(counter->declaration.initial) : NULL;
    const Expression *test = NULL;
    const Statement *updates = NULL;
    if (repeat->kind == STATEMENT_WHILE) {
        test = repeat->while_statement.condition;
        updates = repeat->while_statement.body;
    } else if (repeat->kind == STATEMENT_FOR && repeat->for_statement.initial == NULL &&
               repeat->for_statement.step == NULL && repeat->for_statement.condition != NULL) {
        test = repeat->for_statement.condition;
        updates = repeat->for_statement.body;
    }
    if (counter->kind != STATEMENT_DECLARATION || !integer_type(counter->declaration.type) ||
        counter_init == NULL || counter_init->kind != EXPRESSION_INT ||
        counter_init->int_literal.value != 0 || updates == NULL || updates->kind != STATEMENT_BLOCK) {
        return false;
    }
    const Symbol *steps = counter->declaration.symbol;
    if (updates->block.count < 2 || updates->block.count > PACKED_DOUBLE_REGISTERS ||
        !increment(LIST_AT(updates->block, Statement, updates->block.count - 1), steps)) {
        return false;
    }
    const Expression *guard = NULL;
    int break_index = -1;
    if (binary(test, OP_AND) && binary(test->binary.left, OP_LESS) &&
        name(test->binary.left->binary.left) == steps) {
        loop->limit = test->binary.left->binary.right;
        guard = test->binary.right;
    } else if (binary(test, OP_LESS) && name(test->binary.left) == steps) {
        loop->limit = test->binary.right;
        for (int i = 0; i + 1 < updates->block.count; i++) {
            const Statement *item = LIST_AT(updates->block, Statement, i);
            if (is_break_if(item)) {
                if (break_index >= 0) {
                    return false;
                }
                break_index = i;
                guard = item->if_statement.condition;
            }
        }
        if (break_index < 0) {
            return false;
        }
    } else {
        return false;
    }
    if (!integer_value(loop->limit, 1) || name(loop->limit) == steps || name(loop->limit) == loop->index) {
        return false;
    }
    loop->total = counted_total(loop, LIST_AT(body->block, Statement, body->block.count - 1), steps, loop->limit);
    if (loop->total == NULL || loop->total == loop->index || loop->total == name(loop->bound) ||
        loop->total == name(loop->limit)) {
        return false;
    }
    for (int i = 0; i < loop->variable_count; i++) {
        int budget = 16;
        if (!initial_value(loop, i, loop->variables[i].initial, 0, &budget)) {
            return false;
        }
    }
    return plan_packed_double_step(loop, guard, updates, break_index);
}
