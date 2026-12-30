#include "codegen/winarm64/winarm64_full.h"

#ifdef RAZUM_ARM64_ENCODER
static void emit_w(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

bool winarm64_leaf(InternalProgram *program, const InternalFunction *entry) {
    const Function *fn = entry->function;
    if (fn->is_library && winarm64_special_leaf(program, entry)) {
        return true;
    }
    if (fn->extern_dll == NULL) {
        return false;
    }
    int stub = winarm64_import_label(program, fn->extern_dll, fn->name);
    ValueType rt = fn->return_type;
    bool narrow = (rt == TYPE_BOOL || rt == TYPE_CHAR || rt == TYPE_BYTE ||
                   rt == TYPE_SHORT || rt == TYPE_USHORT || rt == TYPE_INT || rt == TYPE_UINT);
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    if (!narrow) {
        internal_instruction(program, ENCODER_JUMP, stub, 0);
        return true;
    }
    int locations[ENCODER_ARM64_ARGUMENT_SLOTS];
    int stack_size = 0;
    int slots = internal_arm64_parameters(fn->parameters, false, locations, &stack_size);
    if (slots < 0) {
        return false;
    }
    int stacked = 0;
    for (int i = 0; i < slots; i++) {
        if (locations[i] < 0) {
            stacked++;
        }
    }
    emit_w(program, 0xa9bf7bfdu);
    if (stack_size > 0) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)stack_size);
        for (int s = 0; s < stacked; s++) {
            uint32_t src = (uint32_t)(stack_size + 16 + s * 8);
            uint32_t dst = (uint32_t)(s * 8);
            emit_w(program, 0xf94003eau | ((src >> 3) << 10));
            emit_w(program, 0xf90003eau | ((dst >> 3) << 10));
        }
    }
    internal_instruction(program, ENCODER_CALL, stub, 0);
    const TypeInfo *info = type_info(rt);
    internal_instruction_extra(program, ENCODER_ARM64_EXTEND, ENCODER_RAX, (uint32_t)info->size,
                               info->is_signed ? ARM64_SIGNED : 0u);
    if (stack_size > 0) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)stack_size);
    }
    emit_w(program, 0xa8c17bfdu);
    emit_w(program, 0xd65f03c0u);
    return true;
}
#endif
