#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
static void clear_tail(InternalProgram *program, int offset, int count) {
    if (count <= 16) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        for (int index = 0; index < count; index++) {
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(offset + 4 * index));
        }
        return;
    }
    int repeat = internal_label(program);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)count);
    internal_instruction(program, ENCODER_LABEL, repeat, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
    internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_LINUX_INDEX_STORE, 0, (uint32_t)offset + 8);
    internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, repeat, ENCODER_NOT_EQUAL);
}

bool internal_linux32_initialize(InternalProgram *program, const Symbol *symbol, const Expression *value) {
    int offset = internal_local(program, symbol);
    if (offset < 0 || !internal_linux32_element(symbol->shape->element)) {
        return false;
    }
    ValueType elem = symbol->shape->element->kind;
    int width = internal_linux32_width(elem);
    int elements = symbol->shape->count;
    if (value != NULL && value->kind == EXPRESSION_STRING && elem == TYPE_CHAR) {
        size_t length = value->string.length;
        if (length > (size_t)elements) {
            return false;
        }
        if (length < (size_t)elements) {
            clear_tail(program, offset, (elements + 3) / 4);
        }
        for (size_t index = 0; index < length; index++) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint8_t)value->string.bytes[index]);
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)(offset + (int)index));
            internal_instruction(program, ENCODER_LINUX_STORE, 0, 1);
        }
        return true;
    }
    if (value != NULL && value->kind != EXPRESSION_LIST) {
        return false;
    }
    int provided = value == NULL ? 0 : value->list.count;
    if (provided > elements) {
        return false;
    }
    if (width == 8) {
        int lo_off = internal_linux32_lo(program->cpu);
        int hi_off = internal_linux32_hi(program->cpu);
        if (provided < elements) {
            clear_tail(program, offset + provided * 8, (elements - provided) * 2);
        }
        for (int index = 0; index < provided; index++) {
            if (!internal_linux32_value(program, LIST_AT(value->list, Expression, index), elem)) {
                return false;
            }
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(offset + index * 8 + lo_off));
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, (uint32_t)(offset + index * 8 + hi_off));
        }
        return true;
    }
    if (width == 4) {
        if (elem == TYPE_STRING) {
            for (int index = 0; index < provided; index++) {
                if (!internal_linux32_value(program, LIST_AT(value->list, Expression, index), elem)) {
                    return false;
                }
                internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(offset + 4 * index));
            }
            if (provided < elements) {
                int empty = internal_string_data(program, "", 0);
                if (empty < 0) {
                    return false;
                }
                internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)empty);
                for (int index = provided; index < elements; index++) {
                    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(offset + 4 * index));
                }
            }
            return true;
        }
        if (provided < elements) {
            clear_tail(program, offset + provided * 4, elements - provided);
        }
        for (int index = 0; index < provided; index++) {
            if (!internal_linux32_value(program, LIST_AT(value->list, Expression, index), elem)) {
                return false;
            }
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(offset + 4 * index));
        }
        return true;
    }
    if (provided < elements) {
        clear_tail(program, offset, (elements * width + 3) / 4);
    }
    for (int index = 0; index < provided; index++) {
        if (!internal_linux32_value(program, LIST_AT(value->list, Expression, index), elem)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)(offset + index * width));
        internal_instruction(program, ENCODER_LINUX_STORE, 0, (uint32_t)width);
    }
    return true;
}
#endif
