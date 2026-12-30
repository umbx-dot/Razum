#include "codegen/internal/internal.h"
#include "codegen/internal/internal_peephole.h"

#ifdef RAZUM_ARM64_ENCODER
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

TextBuffer emit_arm64_library(const Program *program, const char *shared_name, const Program *runtime, const PointerList *units, const char **listing) {
    if (program->is_window_program) {
        return (TextBuffer){0};
    }
    InternalProgram lowered = {.label_count = ENCODER_FUNCTION_LABEL, .optimize = program->optimize,
                               .cpu = TARGET_CPU_ARM64, .arm64_sync_output = program->arm64_sync_output, .runtime_libraries = runtime,
                               .arm64_relocatable = shared_name == NULL};
    TextBuffer names = {0};
    TextBuffer symbols = {0};
    TextBuffer result = {0};
    for (int index = 0; index < program->functions.count; index++) {
        const Function *function = LIST_AT(program->functions, Function, index);
        if (!function->is_exported) {
            continue;
        }
        if (names.length >= INT_MAX) {
            goto cleanup;
        }
        EncoderObjectSymbol symbol = {.label = internal_function_label(&lowered, function),
                                      .name = (int)names.length, .section = 1};
        text_append_bytes(&symbols, (const char *)&symbol, sizeof symbol);
        text_append_bytes(&names, function->name, strlen(function->name) + 1);
    }
    for (int index = 0; index < program->globals.count; index++) {
        const GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, index);
        if (!variable->is_exported) {
            continue;
        }
        const InternalGlobal *global = internal_arm64_global_slot(&lowered, variable->symbol);
        int size = internal_arm64_storage(variable->shape, false);
        if (global == NULL || size <= 0 || names.length >= INT_MAX) {
            goto cleanup;
        }
        EncoderObjectSymbol symbol = {.label = (int)global->offset, .name = (int)names.length,
                                      .size = size, .section = global->zero_fill ? 9 : 2};
        text_append_bytes(&symbols, (const char *)&symbol, sizeof symbol);
        text_append_bytes(&names, variable->name, strlen(variable->name) + 1);
    }
    int first_label = 0;
    int last_label = 0;
    if (listing != NULL) {
        first_label = internal_label(&lowered);
        internal_instruction(&lowered, ENCODER_LABEL, first_label, 0);
    }
    if (symbols.length == 0 || !internal_lower_functions(&lowered, false)) {
        goto cleanup;
    }
    internal_arm64_link_asm(&lowered, units, &symbols, &names);
    internal_arm64_runtime(&lowered);
    if (listing != NULL) {
        last_label = internal_label(&lowered);
        internal_instruction(&lowered, ENCODER_LABEL, last_label, 0);
    }
    internal_peephole_optimize(&lowered);
    size_t instructions = lowered.instructions.length / sizeof(EncoderInstruction);
    size_t exports = symbols.length / sizeof(EncoderObjectSymbol);
    size_t soname = shared_name == NULL ? 0 : strlen(shared_name) + 1;
    size_t globals = lowered.writable.length;
    size_t pointers = lowered.arm64_pointer_fixups.length / sizeof(uint64_t);
    const EncoderInstruction *stream = (const EncoderInstruction *)lowered.instructions.data;
    uint64_t relocations = pointers;
    if (shared_name == NULL) {
        for (size_t index = 0; index < instructions; index++) {
            if (stream[index].operation == ENCODER_ARM64_GLOBAL_ADDRESS) {
                relocations += 2;
            } else if (stream[index].operation == ENCODER_ARM64_EXTERNAL_BRANCH) {
                relocations++;
            }
        }
    }
    uint64_t capacity = 4096 + 16 * (uint64_t)instructions + 40 * (uint64_t)exports + 24 * relocations +
                        lowered.data.length + globals + names.length + soname;
    if (capacity > INT_MAX) {
        goto cleanup;
    }
    int32_t *positions = arena_alloc((size_t)lowered.label_count * sizeof *positions);
    uint8_t *image = arena_alloc((size_t)capacity);
    int length = rzc_encode_arm64_library(image, (int64_t)capacity,
                                          (EncoderInstruction *)lowered.instructions.data, (int64_t)instructions,
                                          (uint8_t *)lowered.data.data, (int64_t)lowered.data.length, positions, lowered.label_count,
                                          (EncoderObjectSymbol *)symbols.data, (int64_t)exports,
                                          (uint8_t *)names.data, (int64_t)names.length,
                                          (uint8_t *)shared_name, (int64_t)soname,
                                          (uint8_t *)lowered.writable.data, (int64_t)globals, (int)lowered.arm64_zero_fill,
                                          (uint64_t *)lowered.arm64_pointer_fixups.data, (int64_t)pointers);
    if (length >= 0) {
        result = (TextBuffer){.data = (char *)image, .length = (size_t)length, .capacity = (size_t)capacity};
        if (listing != NULL) {
            *listing = internal_arm64_listing(&lowered, image, positions, first_label, last_label);
        }
    }
cleanup:
    free(lowered.instructions.data);
    free(lowered.data.data);
    free(lowered.writable.data);
    free(lowered.globals.items);
    free(lowered.strings.items);
    free(lowered.arm64_asm_labels.items);
    free(lowered.arm64_asm_references.items);
    free(lowered.arm64_pointer_fixups.data);
    free(names.data);
    free(symbols.data);
    return result;
}
#endif
