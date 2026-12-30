#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

#include "common/arena.h"

static void emit_word(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_ARM64_ASM_WORD, 0, w);
}

int bsd_arm64_import_label(InternalProgram *program, const char *symbol) {
    for (int i = 0; i < program->darwin_imports.count; i++) {
        const DarwinArm64Import *imp = LIST_AT(program->darwin_imports, DarwinArm64Import, i);
        if (strcmp(imp->symbol, symbol) == 0) {
            return imp->label;
        }
    }
    DarwinArm64Import *imp = arena_alloc(sizeof *imp);
    imp->symbol = symbol;
    imp->label = internal_label(program);
    list_push(&program->darwin_imports, imp);
    return imp->label;
}

void bsd_arm64_emit_stubs(InternalProgram *program) {
    for (int i = 0; i < program->darwin_imports.count; i++) {
        const DarwinArm64Import *imp = LIST_AT(program->darwin_imports, DarwinArm64Import, i);
        internal_instruction(program, ENCODER_LABEL, imp->label, 0);
        emit_word(program, 0xd503201fu);
        emit_word(program, 0xd503201fu);
        emit_word(program, 0xd61f0200u);
    }
}

void bsd_arm64_entry(InternalProgram *program, int main_label, bool void_main) {
    emit_word(program, 0xf94003e0u);
    emit_word(program, 0x910023e1u);
    emit_word(program, 0x8b000c22u);
    emit_word(program, 0x91002042u);
    internal_instruction_extra(program, ENCODER_ARM64_GLOBAL_ADDRESS, ENCODER_ARM64_SCRATCH, 0, 1);
    emit_word(program, 0xf9000120u);
    emit_word(program, 0xf9000521u);
    emit_word(program, 0xf9000922u);
    if (program->arguments) {
        emit_word(program, 0xaa0003e9u);
        emit_word(program, 0xaa0103e0u);
        emit_word(program, 0xaa0903e1u);
    }
    internal_instruction(program, ENCODER_CALL, main_label, 0);
    if (void_main) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    }
    internal_instruction(program, ENCODER_CALL, bsd_arm64_import_label(program, "_exit"), 0);
}

static void emit_bsd_stdout(InternalProgram *program) {
    int write_stub = bsd_arm64_import_label(program, "_write");
    int loop = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_LABEL, 0);
    emit_word(program, 0x52800023u);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_AGAIN, 0);
    emit_word(program, 0xa9bd7bfdu);
    emit_word(program, 0xa90153f3u);
    emit_word(program, 0xf90013f5u);
    emit_word(program, 0xaa0303f3u);
    emit_word(program, 0xaa0103f4u);
    emit_word(program, 0xaa0203f5u);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    emit_word(program, 0xf10002bfu);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    emit_word(program, 0xaa1303e0u);
    emit_word(program, 0xaa1403e1u);
    emit_word(program, 0xaa1503e2u);
    internal_instruction(program, ENCODER_CALL, write_stub, 0);
    emit_word(program, 0xf100001fu);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_LESS_EQUAL);
    emit_word(program, 0x8b000294u);
    emit_word(program, 0xcb0002b5u);
    internal_instruction(program, ENCODER_JUMP, loop, 0);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_DONE, 0);
    emit_word(program, 0xf94013f5u);
    emit_word(program, 0xa94153f3u);
    emit_word(program, 0xa8c37bfdu);
    emit_word(program, 0xd65f03c0u);
}

static void emit_bsd_alloc(InternalProgram *program) {
    int mmap_stub = bsd_arm64_import_label(program, "_mmap");
    int fail = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->allocate_array_label, 0);
    emit_word(program, 0xa9be7bfdu);
    emit_word(program, 0xf9000bf3u);
    emit_word(program, 0x91004013u);
    emit_word(program, 0xd2800000u);
    emit_word(program, 0xaa1303e1u);
    emit_word(program, 0xd2800062u);
    emit_word(program, 0xd2820043u);
    emit_word(program, 0x92800004u);
    emit_word(program, 0xd2800005u);
    internal_instruction(program, ENCODER_CALL, mmap_stub, 0);
    emit_word(program, 0xb100041fu);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_word(program, 0xf9000013u);
    emit_word(program, 0x91004000u);
    emit_word(program, 0xf9400bf3u);
    emit_word(program, 0xa8c27bfdu);
    emit_word(program, 0xd65f03c0u);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    emit_word(program, 0xd2800000u);
    emit_word(program, 0xf9400bf3u);
    emit_word(program, 0xa8c27bfdu);
    emit_word(program, 0xd65f03c0u);
}

static void emit_bsd_release(InternalProgram *program) {
    int munmap_stub = bsd_arm64_import_label(program, "_munmap");
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->release_array_label, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    emit_word(program, 0xd1004000u);
    emit_word(program, 0xf9400001u);
    internal_instruction(program, ENCODER_JUMP, munmap_stub, 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    emit_word(program, 0xd65f03c0u);
}

static void emit_bsd_read_byte(InternalProgram *program) {
    int read_stub = bsd_arm64_import_label(program, "_read");
    int fail = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->read_input_byte_label, 0);
    emit_word(program, 0xa9be7bfdu);
    emit_word(program, 0xd2800000u);
    emit_word(program, 0x910043e1u);
    emit_word(program, 0xd2800022u);
    internal_instruction(program, ENCODER_CALL, read_stub, 0);
    emit_word(program, 0xf100001fu);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_LESS_EQUAL);
    emit_word(program, 0x394043e0u);
    emit_word(program, 0xa8c27bfdu);
    emit_word(program, 0xd65f03c0u);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    emit_word(program, 0x92800000u);
    emit_word(program, 0xa8c27bfdu);
    emit_word(program, 0xd65f03c0u);
}

void bsd_arm64_runtime(InternalProgram *program) {
    if (program->writes) {
        emit_bsd_stdout(program);
    }
    if (program->decimal_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->decimal_label, 0);
        internal_instruction(program, ENCODER_ARM64_PRINT_DECIMAL, ENCODER_WRITE_LABEL, 0);
    }
    if (program->divide_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->divide_fault_label, 0);
        internal_instruction(program, ENCODER_ARM64_DIVIDE_FAULT, 0, 0);
    }
    if (program->bounds_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->bounds_fault_label, 0);
        internal_instruction(program, ENCODER_ARM64_BOUNDS_FAULT, 0, 0);
    }
    if (program->allocate_array_label != 0) {
        emit_bsd_alloc(program);
    }
    if (program->release_array_label != 0) {
        emit_bsd_release(program);
    }
    if (program->find_byte_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->find_byte_label, 0);
        internal_instruction(program, ENCODER_ARM64_FIND_BYTE, 0, 0);
    }
    if (program->read_input_byte_label != 0) {
        emit_bsd_read_byte(program);
    }
    if (program->read_input_line_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->read_input_line_label, 0);
        internal_instruction(program, ENCODER_ARM64_READ_INPUT_LINE, program->read_input_byte_label, 0);
    }
    if (program->read_integer_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->read_integer_label, 0);
        internal_instruction(program, ENCODER_ARM64_READ_INTEGER, program->read_input_line_label, 0);
    }
}
#endif
