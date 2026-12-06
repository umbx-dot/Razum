#include "codegen/codegen.h"

#include <string.h>

#include "lexing/token.h"

static void compare_key(FunctionContext *context, const Expression *value, const Token *key, const char *next) {
    const size_t length = key->string_length;
    if (value->type == TYPE_CHAR) {
        emit(context, "cmp r10b, %u", (unsigned)(unsigned char)key->string_value[0]);
        emit(context, "jne %s", next);
        return;
    }
    if (value->type == TYPE_ARRAY) {
        const char *compare = new_label(context, "map_compare");
        emit(context, "cmp rdx, %zu", length);
        emit(context, "je %s", compare);
        emit(context, "cmp rdx, %zu", length + 1);
        emit(context, "jne %s", next);
        emit(context, "cmp byte [r10 + %zu], 0", length);
        emit(context, "jne %s", next);
        emit_label(context, compare);
    }
    for (size_t byte = 0; byte < length; byte++) {
        emit(context, "cmp byte [r10 + %zu], %u", byte, (unsigned)(unsigned char)key->string_value[byte]);
        emit(context, "jne %s", next);
    }
    if (value->type == TYPE_STRING) {
        emit(context, "cmp byte [r10 + %zu], 0", length);
        emit(context, "jne %s", next);
    }
}

void emit_map_lookup(FunctionContext *context, Expression *call) {
    const PointerList *keys = call->call.map_keys;
    Expression *value = LIST_AT(call->call.arguments, Expression, 0);
    if (value->kind == EXPRESSION_STRING) {
        bool found = false;
        for (int index = 0; index < keys->count; index++) {
            const Token *key = LIST_AT(*keys, Token, index);
            found |= key->string_length == value->string.length &&
                     memcmp(key->string_value, value->string.bytes, key->string_length) == 0;
        }
        emit(context, "mov eax, %d", found ? 1 : 0);
        return;
    }
    if (value->type == TYPE_ARRAY) {
        emit_array_value(context, value);
    } else {
        emit_int(context, value);
    }
    emit(context, "mov r10, rax");
    const char *missing = new_label(context, "map_missing");
    const char *done = new_label(context, "map_done");
    if (value->type == TYPE_STRING) {
        emit(context, "test r10, r10");
        emit(context, "jz %s", missing);
    }
    for (int index = 0; index < keys->count; index++) {
        const Token *key = LIST_AT(*keys, Token, index);
        if (value->type == TYPE_CHAR && key->string_length != 1) {
            continue;
        }
        const char *next = new_label(context, "map_next");
        compare_key(context, value, key, next);
        emit(context, "mov eax, %d", call->call.map_membership ? 1 : index);
        emit(context, "jmp %s", done);
        emit_label(context, next);
    }
    emit_label(context, missing);
    emit(context, call->call.map_membership ? "xor eax, eax" : "mov rax, -1");
    emit_label(context, done);
}
