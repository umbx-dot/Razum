#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <inttypes.h>

#include "common/arena.h"

static const char *listing_cpu_name(TargetCPU cpu) {
    switch (cpu) {
        case TARGET_CPU_I386: return "i386";
        case TARGET_CPU_ARM32: return "ARM32";
        case TARGET_CPU_ARM32HF: return "ARM32HF";
        case TARGET_CPU_MIPS: return "MIPS32";
        case TARGET_CPU_MIPSEL: return "MIPSEL32";
        case TARGET_CPU_POWERPC: return "PowerPC32";
        case TARGET_CPU_M68K: return "m68k";
        case TARGET_CPU_SH4: return "SH-4";
        case TARGET_CPU_SPARC: return "SPARC32";
        case TARGET_CPU_ARC700: return "ARC700";
        case TARGET_CPU_RISCV32: return "RISC-V32";
        case TARGET_CPU_LOONG32: return "LoongArch32";
        default: return "Linux32";
    }
}

static int listing_unit_width(TargetCPU cpu) {
    if (cpu == TARGET_CPU_I386) {
        return 1;
    }
    if (cpu == TARGET_CPU_M68K || cpu == TARGET_CPU_SH4 || cpu == TARGET_CPU_ARC700) {
        return 2;
    }
    return 4;
}

static void listing_data(TextBuffer *output, const char *data, size_t length) {
    for (size_t start = 0; start < length; start += 16) {
        char bytes[16 * 5 + 1];
        char preview[17];
        static const char hex[] = "0123456789abcdef";
        size_t used = 0;
        size_t count = length - start < 16 ? length - start : 16;
        for (size_t index = 0; index < count; index++) {
            uint8_t byte = (uint8_t)data[start + index];
            if (index != 0) {
                bytes[used++] = ',';
            }
            bytes[used++] = '0';
            bytes[used++] = 'x';
            bytes[used++] = hex[byte >> 4];
            bytes[used++] = hex[byte & 15];
            preview[index] = byte >= 32 && byte < 127 ? (char)byte : '.';
        }
        bytes[used] = '\0';
        preview[count] = '\0';
        text_line(output, "    .byte %s  // %s", bytes, preview);
    }
}

static void listing_code(TextBuffer *output, const uint8_t *image, int start, int target, int unit, bool big) {
    if (unit == 1) {
        for (int at = start; at < target; at += 16) {
            char bytes[16 * 5 + 1];
            static const char hex[] = "0123456789abcdef";
            size_t used = 0;
            int count = target - at < 16 ? target - at : 16;
            for (int index = 0; index < count; index++) {
                uint8_t byte = image[at + index];
                if (index != 0) {
                    bytes[used++] = ',';
                }
                bytes[used++] = '0';
                bytes[used++] = 'x';
                bytes[used++] = hex[byte >> 4];
                bytes[used++] = hex[byte & 15];
            }
            bytes[used] = '\0';
            text_line(output, "    .byte %s  // file +0x%08x", bytes, (unsigned)at);
        }
        return;
    }
    for (int at = start; at < target; at += unit) {
        if (unit == 2 && at + 2 <= target) {
            uint16_t half = big ? (uint16_t)(((uint16_t)image[at] << 8) | image[at + 1])
                                : (uint16_t)(image[at] | ((uint16_t)image[at + 1] << 8));
            text_line(output, "    .short 0x%04" PRIx16 "  // file +0x%08x", half, (unsigned)at);
        } else if (unit == 4 && at + 4 <= target) {
            uint32_t word = big ? (((uint32_t)image[at] << 24) | ((uint32_t)image[at + 1] << 16) |
                                   ((uint32_t)image[at + 2] << 8) | image[at + 3])
                                : ((uint32_t)image[at] | ((uint32_t)image[at + 1] << 8) |
                                   ((uint32_t)image[at + 2] << 16) | ((uint32_t)image[at + 3] << 24));
            text_line(output, "    .word 0x%08" PRIx32 "  // file +0x%08x", word, (unsigned)at);
        } else {
            text_line(output, "    .byte 0x%02x  // file +0x%08x", (unsigned)image[at], (unsigned)at);
            at -= unit - 1;
        }
    }
}

static void listing_locals(TextBuffer *output, const Function *function) {
    for (int index = 0; index < function->locals.count; index++) {
        const Symbol *symbol = LIST_AT(function->locals, Symbol, index);
        int offset = internal_linux32_slot(function, symbol);
        if (offset >= 0 && symbol->name != NULL) {
            text_line(output, "    // local %s at sp + %d", symbol->name, offset);
        }
    }
}

const char *internal_linux32_listing(const InternalProgram *program, const uint8_t *image, const int32_t *positions,
                                     int first_label, int last_label, size_t data_offset) {
    TextBuffer output = {0};
    const Function **functions = arena_alloc((size_t)program->label_count * sizeof *functions);
    for (int index = 0; index < program->functions.count; index++) {
        const InternalFunction *entry = LIST_AT(program->functions, InternalFunction, index);
        functions[entry->label] = entry->function;
    }
    bool big = internal_linux32_big_endian(program->cpu);
    int unit = listing_unit_width(program->cpu);
    text_line(&output, "// Linux %s Rasm listing", listing_cpu_name(program->cpu));
    text_line(&output, ".text");
    int at = positions[first_label];
    const EncoderInstruction *instructions = (const EncoderInstruction *)program->instructions.data;
    size_t count = program->instructions.length / sizeof *instructions;
    for (size_t index = 0; index < count; index++) {
        if (instructions[index].operation != ENCODER_LABEL) {
            continue;
        }
        int label = instructions[index].first;
        if (positions[label] < 0) {
            continue;
        }
        int target = positions[label];
        if (at < target) {
            listing_code(&output, image, at, target, unit, big);
            at = target;
        }
        if (label == first_label || label == last_label) {
            continue;
        }
        const Function *function = functions[label];
        if (function != NULL && function->name != NULL) {
            text_line(&output, ".L%d:  // %s", label, function->name);
        } else {
            text_line(&output, ".L%d:", label);
        }
        if (function != NULL) {
            listing_locals(&output, function);
        }
    }
    if (program->data.length != 0) {
        text_line(&output, "    // embedded literals");
        listing_data(&output, program->data.data, program->data.length);
    }
    if (program->writable.length != 0) {
        text_line(&output, ".data");
        const char *bytes = data_offset != 0 ? (const char *)image + data_offset : program->writable.data;
        listing_data(&output, bytes, program->writable.length);
    }
    if (program->arm64_zero_fill != 0) {
        text_line(&output, ".bss");
        text_line(&output, "    .zero %zu", program->arm64_zero_fill);
    }
    return output.data;
}
#endif
