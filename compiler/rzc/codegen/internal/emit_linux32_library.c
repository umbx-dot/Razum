#include "codegen/internal/internal.h"
#include "codegen/internal/internal_peephole.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static bool align_wide_arg(TargetCPU cpu) {
    return cpu == TARGET_CPU_ARM32 || cpu == TARGET_CPU_ARM32HF || cpu == TARGET_CPU_MIPS ||
           cpu == TARGET_CPU_MIPSEL || cpu == TARGET_CPU_POWERPC;
}

static int c_arg_offset(TargetCPU cpu, int frame, int word) {
    if (cpu == TARGET_CPU_I386 || cpu == TARGET_CPU_M68K) {
        return frame + 20 + word * 4;
    }
    if (cpu == TARGET_CPU_ARM32 || cpu == TARGET_CPU_ARM32HF) {
        return frame + 24 + word * 4;
    }
    if (cpu == TARGET_CPU_SPARC) {
        return frame + 76 + word * 4;
    }
    if (cpu == TARGET_CPU_POWERPC) {
        return word < 8 ? frame + 16 + word * 4 : frame + 56 + (word - 8) * 4;
    }
    return frame + 8 + word * 4;
}

static int return_mode(ValueType type) {
    if (type == TYPE_LONG || type == TYPE_ULONG) {
        return 2;
    }
    if (type == TYPE_FLOAT) {
        return 3;
    }
    if (type == TYPE_DOUBLE) {
        return 4;
    }
    if (type == TYPE_POINTER || type == TYPE_STRING || type == TYPE_FUNCTION) {
        return 5;
    }
    return 1;
}

static bool emit_export_thunk(InternalProgram *program, const Function *function, int thunk_label, int body_label) {
    if (!internal_linux32_signature(function)) {
        return false;
    }
    int count = function->parameters.count;
    int frame = count == 0 ? 16 : ((count * 8 + 15) & ~15);
    bool big = internal_linux32_big_endian(program->cpu);
    bool align_wide = align_wide_arg(program->cpu);
    internal_instruction(program, ENCODER_LABEL, thunk_label, 0);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 0, (uint32_t)frame);
    int word = 0;
    for (int index = 0; index < count; index++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        int slot = (count - 1 - index) * 8;
        if (parameter->shape->kind == TYPE_ARRAY && parameter->shape->count < 0) {
            int ptr_offset = c_arg_offset(program->cpu, frame, word++);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)ptr_offset);
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)slot);
            if (align_wide && (word & 1) != 0) {
                word++;
            }
            int len_word = big ? word + 1 : word;
            int len_offset = c_arg_offset(program->cpu, frame, len_word);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)len_offset);
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(slot + 4));
            word += 2;
        } else if (internal_linux32_wide(parameter->type)) {
            if (align_wide && (word & 1) != 0) {
                word++;
            }
            int first_offset = c_arg_offset(program->cpu, frame, word);
            int second_offset = c_arg_offset(program->cpu, frame, word + 1);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)first_offset);
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)slot);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)second_offset);
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(slot + 4));
            word += 2;
        } else {
            int arg_offset = c_arg_offset(program->cpu, frame, word++);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)arg_offset);
            if (parameter->type == TYPE_BOOL || (is_integer(parameter->type) && type_info(parameter->type)->size < 4)) {
                internal_linux32_narrow(program, parameter->type);
            }
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)slot);
        }
    }
    internal_call(program, body_label);
    internal_instruction(program, ENCODER_LINUX32_THUNK, return_mode(function->return_type), (uint32_t)frame);
    return true;
}

TextBuffer emit_linux32_library(const Program *program, TargetCPU cpu, const char *shared_name,
                                const Program *runtime, const PointerList *units, const char **listing) {
    (void)units;
    if (program->is_window_program) {
        return (TextBuffer){0};
    }
    InternalProgram lowered = {.label_count = ENCODER_FUNCTION_LABEL, .optimize = program->optimize,
                               .cpu = cpu, .runtime_libraries = runtime, .source_program = program};
    TextBuffer names = {0};
    TextBuffer symbols = {0};
    TextBuffer result = {0};
    int first_label = 0;
    int last_label = 0;
    if (listing != NULL) {
        first_label = internal_label(&lowered);
        internal_instruction(&lowered, ENCODER_LABEL, first_label, 0);
    }
    for (int index = 0; index < program->functions.count; index++) {
        const Function *function = LIST_AT(program->functions, Function, index);
        if (!function->is_exported) {
            continue;
        }
        if (names.length >= INT_MAX) {
            goto cleanup;
        }
        int body_label = internal_function_label(&lowered, function);
        int thunk_label = internal_label(&lowered);
        if (!emit_export_thunk(&lowered, function, thunk_label, body_label)) {
            goto cleanup;
        }
        EncoderObjectSymbol symbol = {.label = thunk_label, .name = (int)names.length, .section = 1};
        text_append_bytes(&symbols, (const char *)&symbol, sizeof symbol);
        text_append_bytes(&names, function->name, strlen(function->name) + 1);
    }
    for (int index = 0; index < program->globals.count; index++) {
        const GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, index);
        if (!variable->is_exported) {
            continue;
        }
        const InternalGlobal *global = internal_linux32_global_slot(&lowered, variable->symbol);
        int size = owned_record(variable->shape) ? -1 : internal_linux32_storage(variable->shape);
        if (global == NULL || size <= 0 || names.length >= INT_MAX) {
            goto cleanup;
        }
        EncoderObjectSymbol symbol = {.label = (int)global->offset, .name = (int)names.length,
                                      .size = size, .section = global->zero_fill ? 9 : 2};
        text_append_bytes(&symbols, (const char *)&symbol, sizeof symbol);
        text_append_bytes(&names, variable->name, strlen(variable->name) + 1);
    }
    if (symbols.length == 0 || !internal_lower_functions(&lowered, false)) {
        goto cleanup;
    }
    internal_linux32_runtime(&lowered);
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
    uint64_t capacity = 8192 + 64 * (uint64_t)instructions + 64 * (uint64_t)exports +
                        32 * (uint64_t)pointers + (uint64_t)lowered.extra_code_padding +
                        lowered.data.length + globals + names.length + soname;
    if (capacity > INT_MAX) {
        goto cleanup;
    }
    int32_t *positions = arena_alloc((size_t)lowered.label_count * sizeof *positions);
    uint8_t *image = arena_alloc((size_t)capacity);
    int length = rzc_encode_linux32_library(image, (int64_t)capacity,
                                            (EncoderInstruction *)lowered.instructions.data, (int64_t)instructions,
                                            (uint8_t *)lowered.data.data, (int64_t)lowered.data.length,
                                            positions, lowered.label_count,
                                            (EncoderObjectSymbol *)symbols.data, (int64_t)exports,
                                            (uint8_t *)names.data, (int64_t)names.length,
                                            (uint8_t *)shared_name, (int64_t)soname,
                                            (uint8_t *)lowered.writable.data, (int64_t)globals,
                                            (int32_t)lowered.arm64_zero_fill,
                                            (uint64_t *)lowered.arm64_pointer_fixups.data, (int64_t)pointers,
                                            cpu - TARGET_CPU_I386);
    if (length >= 0) {
        result = (TextBuffer){.data = (char *)image, .length = (size_t)length, .capacity = (size_t)capacity};
        if (listing != NULL) {
            *listing = internal_linux32_listing(&lowered, image, positions, first_label, last_label, 0);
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
