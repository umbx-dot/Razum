#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <limits.h>

#include "common/arena.h"
#include "common/diagnostics.h"

TextBuffer internal_image(InternalProgram *program, const char **listing, int first_label) {
#if defined(RAZUM_ARM64_ENCODER) || defined(RAZUM_RISCV64_ENCODER) || defined(RAZUM_LINUX32_ENCODER)
    int last_label = 0;
    if (listing != NULL && program->cpu != TARGET_CPU_X64) {
        last_label = internal_label(program);
        internal_instruction(program, ENCODER_LABEL, last_label, 0);
    }
#else
    (void)listing;
    (void)first_label;
#endif
    size_t count = program->instructions.length / sizeof(EncoderInstruction);
    EncoderInstruction *instructions = (EncoderInstruction *)program->instructions.data;
    enum { IMAGE_RESERVE = 1536, DATA_RESERVE = 4096, DECIMAL_RESERVE = 128 };
    size_t max_instruction = program->cpu == TARGET_CPU_X64 ? 15 : 16;
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu)) {
        max_instruction = 24;
    }
#endif
    uint64_t reserve = IMAGE_RESERVE + (program->separate_data ? DATA_RESERVE : 0) + (uint64_t)program->extra_code_padding +
                       program->writable.length;
#ifdef RAZUM_RISCV64_ENCODER
    size_t wide_literals = 0;
    size_t thread_primitives = 0;
    if (program->cpu == TARGET_CPU_RISCV64) {
        for (size_t index = 0; index < count; index++) {
            wide_literals += instructions[index].operation == ENCODER_MOV_LITERAL;
            thread_primitives += instructions[index].operation == ENCODER_RISCV64_THREAD_PRIMITIVE;
        }
        reserve += 16 * (uint64_t)wide_literals + 80 * (uint64_t)thread_primitives;
    }
#endif
    reserve += program->decimal_label != 0 ? DECIMAL_RESERVE : 0;
    if (reserve >= INT_MAX || program->data.length > INT_MAX - reserve ||
        count > (INT_MAX - reserve - program->data.length) / max_instruction) {
        fatal_error("the internal encoder output exceeds the image size limit");
    }
    size_t capacity = (size_t)reserve + count * max_instruction + program->data.length;
    bool foreign = program->import_symbols.length != 0;
    size_t library_count = program->import_libraries.length / sizeof(EncoderPeLibrary);
    size_t import_count = program->import_symbols.length / sizeof(EncoderPeImport);
    if (foreign) {
        uint64_t import_reserve = internal_import_reserve(program, library_count, import_count);
        if (capacity + import_reserve >= INT_MAX) {
            return (TextBuffer){0};
        }
        capacity += (size_t)import_reserve;
    }
    int64_t labels = program->label_count;
    int32_t *positions = arena_alloc((size_t)labels * sizeof *positions);
    TextBuffer image = {.data = arena_alloc(capacity), .capacity = capacity};
    uint8_t *data = (uint8_t *)program->data.data;
    int imports = program->imports.length != 0 ? ENCODER_PE_IMPORT_LINKED :
                  program->arguments ? ENCODER_PE_IMPORT_ARGUMENTS :
                  program->writes ? ENCODER_PE_IMPORT_STDIO : ENCODER_PE_IMPORT_EXIT;
    int size;
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu)) {
        size = rzc_encode_linux32((uint8_t *)image.data, (int64_t)capacity, instructions, (int64_t)count,
                                  data, (int64_t)program->data.length, positions, labels,
                                  (uint8_t *)program->writable.data, (int64_t)program->writable.length,
                                  (int32_t)program->arm64_zero_fill, (uint64_t *)program->arm64_pointer_fixups.data,
                                  (int64_t)(program->arm64_pointer_fixups.length / sizeof(uint64_t)),
                                  program->cpu - TARGET_CPU_I386);
    } else
#endif
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64) {
        size = rzc_encode_linux_arm64((uint8_t *)image.data, (int64_t)capacity, instructions, (int64_t)count,
                                      data, (int64_t)program->data.length, positions, labels,
                                      (uint8_t *)program->writable.data, (int64_t)program->writable.length,
                                      (int32_t)program->arm64_zero_fill, (uint64_t *)program->arm64_pointer_fixups.data,
                                      (int64_t)(program->arm64_pointer_fixups.length / sizeof(uint64_t)));
    } else
#endif
#ifdef RAZUM_RISCV64_ENCODER
    if (program->cpu == TARGET_CPU_RISCV64) {
        size_t word_capacity = 4 * count + 4 * wide_literals + 20 * thread_primitives;
        Riscv64Instruction *words = arena_alloc(word_capacity * sizeof *words);
        uint8_t *widths = arena_alloc(count);
        size = rzc_encode_linux_riscv64((uint8_t *)image.data, (int64_t)capacity, instructions, (int64_t)count,
                                        data, (int64_t)program->data.length, positions, labels,
                                        words, (int64_t)word_capacity, widths, (int64_t)count,
                                        (uint8_t *)program->writable.data, (int64_t)program->writable.length,
                                        (int32_t)program->arm64_zero_fill, (uint64_t *)program->arm64_pointer_fixups.data,
                                        (int64_t)(program->arm64_pointer_fixups.length / sizeof(uint64_t)));
    } else
#endif
    size = foreign ? rzc_encode_imported_windows((uint8_t *)image.data, (int64_t)capacity, instructions, (int64_t)count,
                                                      data, (int64_t)program->data.length, positions, labels,
                                                      (EncoderPeLibrary *)program->import_libraries.data, (int64_t)library_count,
                                                      (EncoderPeImport *)program->import_symbols.data, (int64_t)import_count,
                                                      (uint8_t *)program->imports.data, (int64_t)program->imports.length, program->window_program)
                       : program->windows ? rzc_encode_windows((uint8_t *)image.data, (int64_t)capacity,
                                                     instructions, (int64_t)count, data, (int64_t)program->data.length, positions, labels,
                                                     (uint8_t *)program->imports.data, (int64_t)program->imports.length,
                                                     imports, program->separate_data, program->window_program)
                                : rzc_encode_linux((uint8_t *)image.data, (int64_t)capacity,
                                                   instructions, (int64_t)count, data, (int64_t)program->data.length, positions, labels,
                                                   program->separate_data, program->readonly);
    if (size < 0) {
        return (TextBuffer){0};
    }
    image.length = (size_t)size;
#ifdef RAZUM_ARM64_ENCODER
    if (listing != NULL && program->cpu == TARGET_CPU_ARM64) {
        *listing = internal_arm64_listing(program, (const uint8_t *)image.data, positions, first_label, last_label);
    }
#endif
#ifdef RAZUM_RISCV64_ENCODER
    if (listing != NULL && program->cpu == TARGET_CPU_RISCV64) {
        bool writable = program->writable.length > 0 || program->arm64_zero_fill > 0;
        *listing = internal_riscv64_listing(program, (const uint8_t *)image.data, positions, first_label, last_label,
                                            true, 176 + (writable ? 56 : 0));
    }
#endif
#ifdef RAZUM_LINUX32_ENCODER
    if (listing != NULL && linux32_cpu(program->cpu)) {
        size_t data_offset = program->writable.length != 0
                                 ? (((size_t)positions[last_label] + program->data.length + 15) & ~(size_t)15)
                                 : 0;
        *listing = internal_linux32_listing(program, (const uint8_t *)image.data, positions, first_label, last_label,
                                            data_offset);
    }
#endif
    return image;
}
#endif
