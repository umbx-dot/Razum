#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <limits.h>
#include <string.h>

#include "common/arena.h"

static bool contains_string(const Shape *shape) {
    if (shape == NULL) {
        return false;
    }
    if (shape->kind == TYPE_STRING) {
        return true;
    }
    return shape->kind == TYPE_ARRAY && contains_string(shape->element);
}

static int global_storage(const Shape *shape) {
    if (shape == NULL || pointer_mode(shape) != POINTER_RAW) {
        return -1;
    }
    if (shape->kind == TYPE_ARRAY) {
        int width = global_storage(shape->element);
        if (width <= 0 || shape->count < 0 || shape->count > (INT_MAX - 16) / width) {
            return -1;
        }
        return width * shape->count;
    }
    int width = internal_linux32_width(shape->kind);
    return width > 0 ? width : -1;
}

static int global_alignment(const Shape *shape) {
    if (shape->kind == TYPE_ARRAY) {
        return global_alignment(shape->element);
    }
    int width = internal_linux32_width(shape->kind);
    return width > 0 ? width : 1;
}

static bool write_global_value(InternalProgram *program, char *data, uint32_t site, const Shape *shape, const Expression *value) {
    if (shape->kind == TYPE_STRING && (value == NULL || value->kind == EXPRESSION_STRING)) {
        int literal = internal_string_data(program, value == NULL ? "" : value->string.bytes,
                                           value == NULL ? 0 : value->string.length);
        if (literal < 0) {
            return false;
        }
        uint64_t fixup = ((uint64_t)(uint32_t)literal << 32) | site;
        text_append_bytes(&program->arm64_pointer_fixups, (const char *)&fixup, sizeof fixup);
        return true;
    }
    if (shape->kind == TYPE_ARRAY && value == NULL && contains_string(shape)) {
        int width = global_storage(shape->element);
        for (int index = 0; index < shape->count; index++) {
            if (!write_global_value(program, data + index * width, site + (uint32_t)(index * width), shape->element, NULL)) {
                return false;
            }
        }
        return true;
    }
    if (value == NULL) {
        return true;
    }
    if (internal_linux32_scalar(shape->kind) && value->kind == EXPRESSION_INT) {
        int width = internal_linux32_width(shape->kind);
        uint32_t bits = (uint32_t)value->int_literal.value;
        bool big = program->cpu == TARGET_CPU_MIPS || program->cpu == TARGET_CPU_POWERPC ||
                   program->cpu == TARGET_CPU_M68K || program->cpu == TARGET_CPU_SPARC;
        for (int index = 0; index < width; index++) {
            int dest = big ? width - 1 - index : index;
            data[dest] = (char)(bits >> (index * 8));
        }
        return true;
    }
    if (shape->kind == TYPE_ARRAY && shape->element->kind == TYPE_CHAR && value->kind == EXPRESSION_STRING) {
        if (value->string.length > (size_t)shape->count) {
            return false;
        }
        memcpy(data, value->string.bytes, value->string.length);
        return true;
    }
    if (shape->kind == TYPE_ARRAY && value->kind == EXPRESSION_LIST) {
        int width = global_storage(shape->element);
        if (value->list.count > shape->count) {
            return false;
        }
        for (int index = 0; index < value->list.count; index++) {
            if (!write_global_value(program, data + index * width, site + (uint32_t)(index * width),
                                    shape->element, LIST_AT(value->list, Expression, index))) {
                return false;
            }
        }
        if (contains_string(shape->element)) {
            for (int index = value->list.count; index < shape->count; index++) {
                if (!write_global_value(program, data + index * width, site + (uint32_t)(index * width),
                                        shape->element, NULL)) {
                    return false;
                }
            }
        }
        return true;
    }
    return false;
}

bool internal_linux32_global(InternalProgram *program, const Symbol *symbol) {
    if (symbol == NULL || symbol->kind != SYMBOL_GLOBAL || symbol->global == NULL) {
        return false;
    }
    for (int index = 0; index < program->globals.count; index++) {
        const InternalGlobal *global = LIST_AT(program->globals, InternalGlobal, index);
        if (global->symbol == symbol) {
            internal_instruction_extra(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, global->offset, global->zero_fill ? 2U : 1U);
            return true;
        }
    }
    const GlobalVariable *source = symbol->global;
    int bytes = global_storage(source->shape);
    bool zero_fill = source->initial == NULL && !contains_string(source->shape);
    size_t length = zero_fill ? program->arm64_zero_fill : program->writable.length;
    if (bytes < 0 || bytes > INT_MAX - 16 || length > (size_t)(INT_MAX - bytes - 16)) {
        return false;
    }
    size_t alignment = (size_t)global_alignment(source->shape);
    size_t padding = (0 - length) & (alignment - 1);
    size_t size = bytes == 0 ? 1 : (size_t)bytes;
    if (zero_fill) {
        program->arm64_zero_fill += size + padding;
    } else {
        char *data = arena_alloc(size + padding);
        if (!write_global_value(program, data + padding, (uint32_t)(length + padding), source->shape, source->initial)) {
            return false;
        }
        text_append_bytes(&program->writable, data, size + padding);
    }
    InternalGlobal *global = arena_alloc(sizeof *global);
    *global = (InternalGlobal){.symbol = symbol, .offset = (uint32_t)(length + padding), .zero_fill = zero_fill};
    list_push(&program->globals, global);
    internal_instruction_extra(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, global->offset, global->zero_fill ? 2U : 1U);
    return true;
}
#endif
