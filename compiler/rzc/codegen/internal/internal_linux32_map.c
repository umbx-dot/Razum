#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <string.h>

#include "lexing/token.h"

static void map_byte(InternalProgram *program, uint32_t offset, unsigned byte, int mismatch) {
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    if (offset != 0) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, offset);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    }
    internal_instruction(program, ENCODER_LINUX_LOAD, 0, 1);
    if (byte == 0) {
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    } else {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, byte);
        internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
    }
    internal_instruction(program, ENCODER_JUMP_IF, mismatch, ENCODER_NOT_EQUAL);
}

bool internal_linux32_map(InternalProgram *program, const Expression *call) {
    const Expression *value = LIST_AT(call->call.arguments, Expression, 0);
    PointerList keys = *call->call.map_keys;
    bool membership = call->call.map_membership;
    uint32_t absent = membership ? 0U : UINT32_MAX;
    if (value->kind == EXPRESSION_STRING) {
        uint32_t result = absent;
        for (int index = 0; index < keys.count; index++) {
            const Token *key = LIST_AT(keys, Token, index);
            if (key->string_length == value->string.length &&
                memcmp(key->string_value, value->string.bytes, key->string_length) == 0) {
                result = membership ? 1U : (uint32_t)index;
                break;
            }
        }
        internal_instruction(program, result == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RAX, result);
        return true;
    }
    bool array = value->type == TYPE_ARRAY;
    bool text = value->type == TYPE_STRING;
    if (program->spills >= 32 ||
        !(array ? internal_linux32_array(program, value) : internal_linux32_expression(program, value))) {
        return false;
    }
    int missing = internal_label(program);
    int done = internal_label(program);
    internal_linux32_save(program, array);
    if (text) {
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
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
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (unsigned char)key->string_value[0]);
            internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_JUMP_IF, next, ENCODER_NOT_EQUAL);
        }
        if (array) {
            int compare = internal_label(program);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, length);
            internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_JUMP_IF, compare, ENCODER_EQUAL);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, length + 1);
            internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_JUMP_IF, next, ENCODER_NOT_EQUAL);
            map_byte(program, length, 0, next);
            internal_instruction(program, ENCODER_LABEL, compare, 0);
        }
        if (array || text) {
            for (uint32_t offset = 0; offset < length; offset++) {
                map_byte(program, offset, (unsigned char)key->string_value[offset], next);
            }
            if (text) {
                map_byte(program, length, 0, next);
            }
        }
        uint32_t found = membership ? 1U : (uint32_t)index;
        internal_instruction(program, found == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RAX, found);
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, next, 0);
    }
    internal_instruction(program, ENCODER_LABEL, missing, 0);
    internal_instruction(program, absent == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RAX, absent);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
    program->spills--;
    return true;
}
#endif
