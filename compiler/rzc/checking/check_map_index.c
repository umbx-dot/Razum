#include "checking/checking.h"

#include <string.h>

#include "common/diagnostics.h"
#include "lexing/token.h"

static void check_key(Checker *checker, Expression *key) {
    ValueType type = check_expression(checker, key);
    if (type != TYPE_STRING && type != TYPE_CHAR &&
        (type != TYPE_ARRAY || key->shape->element->kind != TYPE_CHAR)) {
        compile_error(key->line, key->column, "a map lookup needs a text key");
    }
    hoist_owned_temporary(checker, key);
}

void check_map_index(Checker *checker, Expression *expression) {
    Expression *key = expression->index.index;
    const PointerList *keys = expression->index.base->shape->map_keys;
    check_key(checker, key);
    expression->index.map_index_lowered = true;
    if (key->kind == EXPRESSION_STRING) {
        for (int index = 0; index < keys->count; index++) {
            const Token *candidate = LIST_AT(*keys, Token, index);
            if (candidate->string_length == key->string.length &&
                memcmp(candidate->string_value, key->string.bytes, key->string.length) == 0) {
                Expression *offset = new_expression(EXPRESSION_INT, key->line, key->column);
                offset->int_literal.value = index;
                expression->index.index = offset;
                return;
            }
        }
        compile_error(key->line, key->column, "map has no key '%s'", key->string.bytes);
    }
    Expression *lookup = new_expression(EXPRESSION_CALL, key->line, key->column);
    lookup->call.map_keys = keys;
    arena_list_push(&lookup->call.arguments, key);
    expression->index.index = lookup;
}

ValueType check_map_membership(Checker *checker, Expression *call) {
    if (call->call.arguments.count != 2) {
        compile_error(call->line, call->column, "has_key takes a map and a text key");
    }
    Expression *map = LIST_AT(call->call.arguments, Expression, 0);
    if (check_expression(checker, map) != TYPE_ARRAY || map->kind != EXPRESSION_NAME || map->shape->map_keys == NULL) {
        compile_error(map->line, map->column, "has_key needs a named map");
    }
    Expression *key = LIST_AT(call->call.arguments, Expression, 1);
    check_key(checker, key);
    call->call.arguments.items[0] = key;
    call->call.arguments.count = 1;
    call->call.map_keys = map->shape->map_keys;
    call->call.map_membership = true;
    return TYPE_BOOL;
}
