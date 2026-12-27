#include "codegen/codegen.h"

#include "analysis/analysis.h"

static bool stable_symbol(const Symbol *symbol, const Statement *body, const Statement *step) {
    return symbol->kind != SYMBOL_GLOBAL && !symbol->address_taken && !symbol->is_reference &&
           !statement_writes_symbol(body, symbol) && !statement_writes_symbol(step, symbol);
}

static bool invariant_type(ValueType t) {
    return is_integer(t) || t == TYPE_POINTER || t == TYPE_DOUBLE;
}

static int invariant_cost(const Expression *value, const Statement *body, const Statement *step, int *budget) {
    if (value == NULL || *budget <= 0 || (value->kind == EXPRESSION_NAME && value->name.moves_owner)) {
        return -1;
    }
    --*budget;
    switch (value->kind) {
        case EXPRESSION_NAME:
            return invariant_type(value->type) && stable_symbol(value->name.symbol, body, step) ? 0 : -1;
        case EXPRESSION_INT:
        case EXPRESSION_DOUBLE:
            return invariant_type(value->type) ? 0 : -1;
        case EXPRESSION_CAST:
            return invariant_type(value->type) && invariant_type(value->cast.operand->type)
                   ? invariant_cost(value->cast.operand, body, step, budget) : -1;
        case EXPRESSION_UNARY: {
            if (!invariant_type(value->type)) {
                return -1;
            }
            int cost = invariant_cost(value->unary.operand, body, step, budget);
            return cost < 0 ? -1 : cost + 1;
        }
        case EXPRESSION_BINARY: {
            if (!invariant_type(value->type)) {
                return -1;
            }
            int left = invariant_cost(value->binary.left, body, step, budget);
            int right = invariant_cost(value->binary.right, body, step, budget);
            Operator op = value->binary.operator;
            int cost = op == OP_DIVIDE || op == OP_REMAINDER ? 2 : 1;
            return left < 0 || right < 0 ? -1 : left + right + cost;
        }
        case EXPRESSION_ADDRESS: {
            const Expression *place = value->unary.operand;
            if (place->kind != EXPRESSION_INDEX || place->index.base->kind != EXPRESSION_NAME ||
                place->index.base->type != TYPE_POINTER) {
                return -1;
            }
            int base = invariant_cost(place->index.base, body, step, budget);
            int index = invariant_cost(place->index.index, body, step, budget);
            return base < 0 || index < 0 ? -1 : index + 2;
        }
        default:
            return -1;
    }
}

int loop_invariant_prefix_count(const Statement *body, const Statement *step) {
    if (body == NULL || body->kind != STATEMENT_BLOCK || body->block.count < 2) {
        return 0;
    }
    int hoisted = 0;
    int limit = body->block.count - 1;
    if (limit > 8) {
        limit = 8;
    }
    for (int idx = 0; idx < limit; idx++) {
        const Statement *decl = LIST_AT(body->block, Statement, idx);
        if (decl->kind != STATEMENT_DECLARATION || decl->declaration.initial == NULL) {
            break;
        }
        const Symbol *target = decl->declaration.symbol;
        if (target == NULL || target->register_name == NULL || pointer_mode(target->shape) != POINTER_RAW ||
            !invariant_type(target->type)) {
            break;
        }
        bool written = false;
        for (int i = idx + 1; i < body->block.count; i++) {
            if (statement_writes_symbol(LIST_AT(body->block, Statement, i), target)) {
                written = true;
                break;
            }
        }
        if (written) {
            break;
        }
        int budget = 16;
        if (invariant_cost(decl->declaration.initial, body, step, &budget) < 2) {
            break;
        }
        hoisted++;
    }
    return hoisted;
}
