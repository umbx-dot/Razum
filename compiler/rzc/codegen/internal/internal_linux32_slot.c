#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_wide(ValueType type) {
    return type == TYPE_LONG || type == TYPE_ULONG;
}

bool internal_linux32_big_endian(TargetCPU cpu) {
    return cpu == TARGET_CPU_MIPS || cpu == TARGET_CPU_POWERPC ||
           cpu == TARGET_CPU_M68K || cpu == TARGET_CPU_SPARC;
}

int internal_linux32_lo(TargetCPU cpu) {
    return internal_linux32_big_endian(cpu) ? 4 : 0;
}

int internal_linux32_hi(TargetCPU cpu) {
    return internal_linux32_big_endian(cpu) ? 0 : 4;
}

int internal_linux32_call_saved(TargetCPU cpu) {
    return cpu == TARGET_CPU_I386 || cpu == TARGET_CPU_M68K ? 4 : 8;
}

bool internal_linux32_scalar(ValueType type) {
    return is_integer(type) || type == TYPE_BOOL || type == TYPE_POINTER || type == TYPE_STRING;
}

bool internal_linux32_element(const Shape *shape) {
    return shape != NULL &&
           (is_integer(shape->kind) || shape->kind == TYPE_BOOL || shape->kind == TYPE_STRING);
}

int internal_linux32_width(ValueType type) {
    if (type == TYPE_BOOL) {
        return 1;
    }
    if (type == TYPE_POINTER || type == TYPE_STRING) {
        return 4;
    }
    return is_integer(type) ? type_info(type)->size : 0;
}

int internal_linux32_bias(TargetCPU cpu, ValueType type) {
    int width = internal_linux32_width(type);
    return internal_linux32_big_endian(cpu) && width > 0 && width < 4 ? 4 - width : 0;
}

bool internal_linux32_type(const Shape *shape) {
    if (shape == NULL) {
        return false;
    }
    return internal_linux32_element(shape) ||
           ((shape->kind == TYPE_ARRAY || shape->kind == TYPE_POINTER) && internal_linux32_element(shape->element));
}

int internal_linux32_slot(const Function *function, const Symbol *symbol) {
    int bytes = 0;
    for (int index = 0; index < function->locals.count; index++) {
        const Symbol *item = LIST_AT(function->locals, Symbol, index);
        if (!internal_linux32_type(item->shape) || (item->is_reference && item->type != TYPE_ARRAY)) {
            return -1;
        }
        int words = internal_linux32_wide(item->type) ? 2 : 1;
        if (item->type == TYPE_ARRAY) {
            if (item->length_label != NULL) {
                words = 2;
            } else {
                int width = internal_linux32_width(item->shape->element->kind);
                if (width <= 0 || item->shape->count <= 0 || item->shape->count > (1008 - bytes) / width) {
                    return -1;
                }
                words = (item->shape->count * width + 3) / 4;
            }
        }
        if (words <= 0 || words > (1008 - bytes) / 4) {
            return -1;
        }
        if (item == symbol) {
            return bytes;
        }
        bytes += 4 * words;
    }
    return symbol == NULL ? (bytes + 15) & ~15 : -1;
}
#endif
