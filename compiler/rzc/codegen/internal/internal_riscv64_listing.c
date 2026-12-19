#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <inttypes.h>

#include "common/arena.h"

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

static void listing_locals(TextBuffer *output, const Function *function) {
    for (int index = 0; index < function->locals.count; index++) {
        const Symbol *symbol = LIST_AT(function->locals, Symbol, index);
        int offset = internal_riscv64_slot(function, symbol);
        if (offset >= 0 && symbol->name != NULL) {
            text_line(output, "    // local %s at sp + %d", symbol->name, offset);
        }
    }
}

static int listing_position(int position, bool word_positions, int code_offset) {
    return word_positions ? code_offset + (position - 1) * 4 : position - 1;
}

const char *internal_riscv64_listing(const InternalProgram *program, const uint8_t *image, const int32_t *positions,
                                     int first_label, int last_label, bool word_positions, int code_offset) {
    TextBuffer output = {0};
    const Function **functions = arena_alloc((size_t)program->label_count * sizeof *functions);
    for (int index = 0; index < program->functions.count; index++) {
        const InternalFunction *entry = LIST_AT(program->functions, InternalFunction, index);
        functions[entry->label] = entry->function;
    }
    text_line(&output, "// Linux RISC-V64 Rasm listing");
    text_line(&output, ".text");
    int at = listing_position(positions[first_label], word_positions, code_offset);
    const EncoderInstruction *instructions = (const EncoderInstruction *)program->instructions.data;
    size_t count = program->instructions.length / sizeof *instructions;
    for (size_t index = 0; index < count; index++) {
        if (instructions[index].operation != ENCODER_LABEL) {
            continue;
        }
        int label = instructions[index].first;
        if (positions[label] <= 0) {
            continue;
        }
        int target = listing_position(positions[label], word_positions, code_offset);
        for (; at < target; at += 4) {
            uint32_t word = (uint32_t)image[at] | ((uint32_t)image[at + 1] << 8) | ((uint32_t)image[at + 2] << 16) |
                            ((uint32_t)image[at + 3] << 24);
            text_line(&output, "    .word 0x%08" PRIx32 "  // file +0x%08x", word, (unsigned)at);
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
        size_t data_start = ((size_t)at + program->data.length + 15) & ~(size_t)15;
        listing_data(&output, (const char *)image + data_start, program->writable.length);
    }
    if (program->arm64_zero_fill != 0) {
        text_line(&output, ".bss");
        text_line(&output, "    .zero %zu", program->arm64_zero_fill);
    }
    return output.data;
}
#endif
