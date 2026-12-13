#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

#include "lexing/token.h"

bool internal_arm64_map(InternalProgram *program, const Expression *call) {
    const Expression *value = LIST_AT(call->call.arguments, Expression, 0);
    PointerList keys = *call->call.map_keys;
    bool membership = call->call.map_membership;
    uint64_t absent = membership ? 0 : UINT64_MAX;
    if (value->kind == EXPRESSION_STRING) {
        uint64_t result = absent;
        for (int index = 0; index < keys.count; index++) {
            const Token *key = LIST_AT(keys, Token, index);
            if (key->string_length == value->string.length && memcmp(key->string_value, value->string.bytes, key->string_length) == 0) {
                result = membership ? 1 : (uint64_t)index;
                break;
            }
        }
        internal_arm64_immediate(program, ENCODER_RAX, result);
        return true;
    }
    bool array = value->type == TYPE_ARRAY;
    bool text = value->type == TYPE_STRING;
    if (!(array ? internal_arm64_array(program, value) : internal_arm64_expression(program, value))) {
        return false;
    }
    int missing = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_ARM64_ADDRESS, ENCODER_RAX);
    if (text) {
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_ARM64_ADDRESS, 0);
        internal_instruction(program, ENCODER_JUMP_IF, missing, ENCODER_EQUAL);
    }
    for (int index = 0; index < keys.count; index++) {
        const Token *key = LIST_AT(keys, Token, index);
        uint32_t length = (uint32_t)key->string_length;
        if (!array && !text && length != 1) {
            continue;
        }
        int next = internal_label(program);
        if (!array && !text) {
            internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_ARM64_ADDRESS, (unsigned char)key->string_value[0]);
            internal_instruction(program, ENCODER_JUMP_IF, next, ENCODER_NOT_EQUAL);
        }
        if (array) {
            int compare = internal_label(program);
            internal_arm64_immediate(program, ENCODER_RCX, length);
            internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RDX, ENCODER_RCX);
            internal_instruction(program, ENCODER_JUMP_IF, compare, ENCODER_EQUAL);
            internal_arm64_immediate(program, ENCODER_RCX, (uint64_t)length + 1);
            internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RDX, ENCODER_RCX);
            internal_instruction(program, ENCODER_JUMP_IF, next, ENCODER_NOT_EQUAL);
            internal_arm64_map_byte(program, length, 0, next);
            internal_instruction(program, ENCODER_LABEL, compare, 0);
        }
        if (array || text) {
            for (uint32_t offset = 0; offset < length; offset++) {
                internal_arm64_map_byte(program, offset, (unsigned char)key->string_value[offset], next);
            }
            if (text) {
                internal_arm64_map_byte(program, length, 0, next);
            }
        }
        internal_arm64_immediate(program, ENCODER_RAX, membership ? 1 : (uint64_t)index);
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, next, 0);
    }
    internal_instruction(program, ENCODER_LABEL, missing, 0);
    internal_arm64_immediate(program, ENCODER_RAX, absent);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    return true;
}
#endif
