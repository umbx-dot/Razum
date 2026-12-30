#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

static void emit_word(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

static void emit_shift_call(InternalProgram *program, int label, int int_args) {
    static const uint32_t moves[6] = {
        0xaa0103e0u, 0xaa0203e1u, 0xaa0303e2u, 0xaa0403e3u, 0xaa0503e4u, 0xaa0603e5u,
    };
    internal_instruction(program, ENCODER_LABEL, label, 0);
    if (int_args == 0) {
        emit_word(program, 0xd61f0000u);
        return;
    }
    emit_word(program, 0xaa0003f0u);
    for (int i = 0; i < int_args; i++) {
        emit_word(program, moves[i]);
    }
    emit_word(program, 0xd61f0200u);
}

static void emit_ret_point(InternalProgram *program, int label) {
    static const uint32_t seq[] = {
        0xa9bf7bfdu, 0xf81f0fe3u, 0xf90007e4u,
        0xaa0003f0u, 0xaa0103e0u, 0xaa0203e1u,
        0xd63f0200u,
        0xf94003e9u, 0xf94007eau, 0xfd000120u, 0xfd000141u,
        0x910043ffu, 0xa8c17bfdu, 0xd65f03c0u,
    };
    internal_instruction(program, ENCODER_LABEL, label, 0);
    for (size_t i = 0; i < sizeof seq / sizeof seq[0]; i++) {
        emit_word(program, seq[i]);
    }
}

static void emit_ret_rect(InternalProgram *program, int label) {
    static const uint32_t seq[] = {
        0xa9bf7bfdu, 0xf81f0fe3u,
        0xaa0003f0u, 0xaa0103e0u, 0xaa0203e1u,
        0xd63f0200u,
        0xf94003e9u, 0x6d000520u, 0x6d010d22u,
        0x910043ffu, 0xa8c17bfdu, 0xd65f03c0u,
    };
    internal_instruction(program, ENCODER_LABEL, label, 0);
    for (size_t i = 0; i < sizeof seq / sizeof seq[0]; i++) {
        emit_word(program, seq[i]);
    }
}

static void emit_cgimage_call(InternalProgram *program, int label) {
    static const uint32_t seq[] = {
        0xa9bf7bfdu, 0x910003fdu, 0xd10043ffu,
        0xaa0003f0u, 0xaa0103e0u, 0xaa0203e1u, 0xaa0303e2u,
        0xaa0403e3u, 0xaa0503e4u, 0xaa0603e5u, 0xaa0703e6u,
        0xf9400ba7u, 0xf9400fa9u, 0xf94013aau, 0xb9402babu,
        0xf100015fu, 0x1a9f07eau,
        0xf90003e9u, 0xb9000bffu, 0x390023eau, 0xb9000febu,
        0xd63f0200u,
        0x910043ffu, 0xa8c17bfdu, 0xd65f03c0u,
    };
    internal_instruction(program, ENCODER_LABEL, label, 0);
    for (size_t i = 0; i < sizeof seq / sizeof seq[0]; i++) {
        emit_word(program, seq[i]);
    }
}

bool darwin_arm64_dl_leaf(InternalProgram *program, const InternalFunction *entry) {
    static const char PREFIX[] = "<rzc>/libraries/os/darwin/sys/";
    const Function *fn = entry->function;
    if (!fn->is_library || strncmp(fn->source_path, PREFIX, sizeof PREFIX - 1) != 0) {
        return false;
    }
    const char *name = fn->name;
    if (strcmp(name, "darwin_dlopen") == 0 || strcmp(name, "darwin_dlsym") == 0) {
        int stub = darwin_arm64_import_label(program, name[8] == 'o' ? "_dlopen" : "_dlsym");
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_JUMP, stub, 0);
        return true;
    }
    if (strcmp(name, "darwin_dlclose") == 0) {
        int stub = darwin_arm64_import_label(program, "_dlclose");
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        emit_word(program, 0xa9bf7bfdu);
        internal_instruction(program, ENCODER_CALL, stub, 0);
        emit_word(program, 0x93407c00u);
        emit_word(program, 0xa8c17bfdu);
        emit_word(program, 0xd65f03c0u);
        return true;
    }
    if (strcmp(name, "darwin_ccall0") == 0) {
        emit_shift_call(program, entry->label, 0);
        return true;
    }
    if (strcmp(name, "darwin_ccall1") == 0) {
        emit_shift_call(program, entry->label, 1);
        return true;
    }
    if (strcmp(name, "darwin_ccall2") == 0 || strcmp(name, "darwin_ccall_f64_1") == 0 ||
        strcmp(name, "darwin_ccall_ret_f64") == 0) {
        emit_shift_call(program, entry->label, 2);
        return true;
    }
    if (strcmp(name, "darwin_ccall3") == 0) {
        emit_shift_call(program, entry->label, 3);
        return true;
    }
    if (strcmp(name, "darwin_ccall4") == 0) {
        emit_shift_call(program, entry->label, 4);
        return true;
    }
    if (strcmp(name, "darwin_ccall5") == 0 || strcmp(name, "darwin_ccall_rect") == 0) {
        emit_shift_call(program, entry->label, 5);
        return true;
    }
    if (strcmp(name, "darwin_ccall6") == 0) {
        emit_shift_call(program, entry->label, 6);
        return true;
    }
    if (strcmp(name, "darwin_ccall_ret_point") == 0) {
        emit_ret_point(program, entry->label);
        return true;
    }
    if (strcmp(name, "darwin_ccall_ret_rect") == 0) {
        emit_ret_rect(program, entry->label);
        return true;
    }
    if (strcmp(name, "darwin_ccall_cgimage") == 0) {
        emit_cgimage_call(program, entry->label);
        return true;
    }
    return false;
}
#endif
