#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_wide(ValueType type) {
    return type == TYPE_LONG || type == TYPE_ULONG || type == TYPE_DOUBLE;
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
    return is_integer(type) || is_floating(type) || type == TYPE_BOOL || type == TYPE_POINTER ||
           type == TYPE_STRING || type == TYPE_FUNCTION;
}

bool internal_linux32_element(const Shape *shape) {
    return shape != NULL && internal_linux32_scalar(shape->kind);
}

int internal_linux32_width(ValueType type) {
    if (type == TYPE_BOOL) {
        return 1;
    }
    if (type == TYPE_FLOAT || type == TYPE_POINTER || type == TYPE_STRING || type == TYPE_FUNCTION) {
        return 4;
    }
    if (type == TYPE_DOUBLE) {
        return 8;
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
    if (shape->kind == TYPE_ARRAY) {
        return internal_linux32_array_width(shape) > 0;
    }
    return internal_linux32_storage(shape) >= 0;
}

int internal_linux32_slot(const Function *function, const Symbol *symbol) {
    int bytes = 0;
    for (int index = 0; index < function->locals.count; index++) {
        const Symbol *item = LIST_AT(function->locals, Symbol, index);
        bool view = item->is_reference && item->length_label != NULL && internal_linux32_array_width(item->shape) > 0;
        int size = view ? 8 : (!item->is_reference ? internal_linux32_storage(item->shape) : -1);
        if (size < 0 || size > ENCODER_LINUX32_FRAME_MAX - bytes) {
            return -1;
        }
        int aligned = size == 0 ? 4 : (size + 3) & ~3;
        if (aligned > ENCODER_LINUX32_FRAME_MAX - bytes) {
            return -1;
        }
        if (item == symbol) {
            return bytes;
        }
        bytes += aligned;
    }
    return symbol == NULL ? (bytes + 15) & ~15 : -1;
}
#endif
