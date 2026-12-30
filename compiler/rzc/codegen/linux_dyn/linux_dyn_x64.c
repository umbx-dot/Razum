#include "codegen/linux_dyn/linux_dyn.h"
#include "codegen/internal/generated_assembly.h"

#include <string.h>

#include "common/arena.h"

const char *linux_dyn_map_soname(const char *dll) {
    if (dll == NULL || dll[0] == '\0') {
        return "libc.so.6";
    }
    if (strcmp(dll, "libc") == 0 || strcmp(dll, "c") == 0 || strcmp(dll, "msvcrt") == 0) {
        return "libc.so.6";
    }
    if (strcmp(dll, "libm") == 0 || strcmp(dll, "m") == 0) {
        return "libm.so.6";
    }
    if (strcmp(dll, "libdl") == 0 || strcmp(dll, "dl") == 0) {
        return "libdl.so.2";
    }
    if (strcmp(dll, "libpthread") == 0 || strcmp(dll, "pthread") == 0) {
        return "libpthread.so.0";
    }
    if (strcmp(dll, "librt") == 0 || strcmp(dll, "rt") == 0) {
        return "librt.so.1";
    }
    if (strstr(dll, ".so") != NULL) {
        return dll;
    }
    size_t len = strlen(dll);
    bool has_lib = len >= 3u && strncmp(dll, "lib", 3) == 0;
    size_t total = (has_lib ? 0u : 3u) + len + 4u;
    char *out = arena_alloc(total);
    if (has_lib) {
        memcpy(out, dll, len);
        memcpy(out + len, ".so", 4u);
    } else {
        memcpy(out, "lib", 3u);
        memcpy(out + 3u, dll, len);
        memcpy(out + 3u + len, ".so", 4u);
    }
    return out;
}

#ifdef RAZUM_INTERNAL_ENCODER

void linux_dyn_x64_emit_entry(GeneratedAssembly *assembly, int main_label, int flush_label, int exit_index,
                              bool arguments, bool void_main, bool environment) {
    GeneratedOperand stack = {.kind = GENERATED_MEMORY, .reg = ENCODER_RSP, .width = 8};
    if (environment) {
        generated_modrm(&assembly->program, 0x8b, ENCODER_RAX, stack, 0, 0);
        GeneratedOperand entries = stack;
        entries.index = ENCODER_RAX + 1;
        entries.scale = 3;
        entries.displacement = 16;
        generated_modrm(&assembly->program, 0x8d, ENCODER_RAX, entries, 0, 0);
        GeneratedOperand slot = {.kind = GENERATED_MEMORY, .width = 8,
                                 .symbol = generated_label(assembly, "rz@environment")->value + 1};
        generated_modrm(&assembly->program, 0x89, ENCODER_RAX, slot, 0, 0);
    }
    if (arguments) {
        generated_modrm(&assembly->program, 0x8b, ENCODER_RDX, stack, 0, 0);
        stack.displacement = 8;
        generated_modrm(&assembly->program, 0x8d, ENCODER_RCX, stack, 0, 0);
    }
    internal_instruction(&assembly->program, ENCODER_SUB_RSP, 0, 32);
    internal_instruction(&assembly->program, ENCODER_CALL, main_label, 0);
    if (void_main) {
        internal_instruction(&assembly->program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    }
    if (flush_label >= 0) {
        internal_instruction(&assembly->program, ENCODER_STORE_STACK32, ENCODER_RAX, 24);
        internal_instruction(&assembly->program, ENCODER_CALL, flush_label, 0);
        internal_instruction(&assembly->program, ENCODER_LOAD_STACK32, ENCODER_RAX, 24);
    }
    internal_instruction(&assembly->program, ENCODER_MOV_REG32, ENCODER_RDI, ENCODER_RAX);
    if (exit_index >= 0) {
        internal_instruction(&assembly->program, ENCODER_CALL_IMPORT, exit_index, 0);
    } else {
        internal_instruction(&assembly->program, ENCODER_MOV_IMM, ENCODER_RAX, 231);
        internal_instruction(&assembly->program, ENCODER_SYSCALL, 0, 0);
    }
}

TextBuffer linux_dyn_x64_convert_pe(const GeneratedAssembly *assembly, const TextBuffer *pe) {
    size_t count = (size_t)assembly->imports->count;
    const char **dlls = arena_alloc((count > 0 ? count : 1u) * sizeof *dlls);
    const char **syms = arena_alloc((count > 0 ? count : 1u) * sizeof *syms);
    uint32_t *slots = arena_alloc((count > 0 ? count : 1u) * sizeof *slots);
    const EncoderPeImport *pe_imps = (const EncoderPeImport *)assembly->program.import_symbols.data;
    size_t pe_imp_count = assembly->program.import_symbols.length / sizeof(EncoderPeImport);
    for (size_t i = 0; i < count; i++) {
        const char *ref = LIST_AT(*assembly->imports, const char, (int)i);
        const char *sep = strchr(ref, '@');
        if (sep != NULL) {
            dlls[i] = arena_copy_text(ref, (size_t)(sep - ref));
            syms[i] = sep + 1;
        } else {
            dlls[i] = "libc";
            syms[i] = ref;
        }
        slots[i] = i < pe_imp_count ? (uint32_t)pe_imps[i].slot : (uint32_t)i;
    }
    size_t icount = assembly->program.instructions.length / sizeof(EncoderInstruction);
    const EncoderInstruction *insns = (const EncoderInstruction *)assembly->program.instructions.data;
    size_t rcount = 0u;
    for (size_t i = 0; i < icount; i++) {
        rcount += insns[i].operation == ENCODER_DATA_POINTER;
    }
    uint32_t *rebases = rcount > 0u ? arena_alloc(rcount * sizeof *rebases) : NULL;
    size_t r = 0u;
    for (size_t i = 0; i < icount; i++) {
        if (insns[i].operation == ENCODER_DATA_POINTER) {
            rebases[r++] = insns[i].second;
        }
    }
    return linux_dyn_build_elf64((const uint8_t *)pe->data, pe->length, dlls, syms, slots, count, rebases, rcount);
}
#endif
