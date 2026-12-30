#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

#include "common/arena.h"

static void emit_word(InternalProgram *p, uint32_t w) {
    internal_instruction(p, ENCODER_RISCV64_ASM_WORD, 0, w);
}

int bsd_riscv64_import_label(InternalProgram *program, const char *symbol) {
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

void bsd_riscv64_emit_stubs(InternalProgram *program) {
    for (int i = 0; i < program->darwin_imports.count; i++) {
        const DarwinArm64Import *imp = LIST_AT(program->darwin_imports, DarwinArm64Import, i);
        internal_instruction(program, ENCODER_LABEL, imp->label, 0);
        emit_word(program, 0x00000013u);
        emit_word(program, 0x00000013u);
        emit_word(program, 0x00030067u);
    }
}

void bsd_riscv64_entry(InternalProgram *program, int main_label, bool void_main) {
    emit_word(program, 0x00013503u);
    emit_word(program, 0x00810593u);
    emit_word(program, 0x00351293u);
    emit_word(program, 0x00558633u);
    emit_word(program, 0x00860613u);
    internal_instruction_extra(program, ENCODER_RISCV64_GLOBAL_ADDRESS, ENCODER_RISCV64_RESULT, 0, 1);
    emit_word(program, 0x00a33023u);
    emit_word(program, 0x00b33423u);
    emit_word(program, 0x00c33823u);
    if (program->arguments) {
        emit_word(program, 0x00050293u);
        emit_word(program, 0x00058513u);
        emit_word(program, 0x00028593u);
    }
    internal_instruction(program, ENCODER_CALL, main_label, 0);
    if (void_main) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    }
    internal_instruction(program, ENCODER_CALL, bsd_riscv64_import_label(program, "_exit"), 0);
}

static void emit_bsd_stdout(InternalProgram *program) {
    int write_stub = bsd_riscv64_import_label(program, "_write");
    int loop = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_LABEL, 0);
    emit_word(program, 0x00100293u);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_AGAIN, 0);
    emit_word(program, 0xfe010113u);
    emit_word(program, 0x00113c23u);
    emit_word(program, 0x01213823u);
    emit_word(program, 0x01313423u);
    emit_word(program, 0x01413023u);
    emit_word(program, 0x00028913u);
    emit_word(program, 0x00058993u);
    emit_word(program, 0x00060a13u);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    emit_word(program, 0x000a0513u);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    emit_word(program, 0x00090513u);
    emit_word(program, 0x00098593u);
    emit_word(program, 0x000a0613u);
    internal_instruction(program, ENCODER_CALL, write_stub, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_LESS_EQUAL);
    emit_word(program, 0x00a989b3u);
    emit_word(program, 0x40aa0a33u);
    internal_instruction(program, ENCODER_JUMP, loop, 0);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_DONE, 0);
    emit_word(program, 0x00013a03u);
    emit_word(program, 0x00813983u);
    emit_word(program, 0x01013903u);
    emit_word(program, 0x01813083u);
    emit_word(program, 0x02010113u);
    emit_word(program, 0x00008067u);
}

static void emit_bsd_alloc(InternalProgram *program) {
    int mmap_stub = bsd_riscv64_import_label(program, "_mmap");
    int fail = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->allocate_array_label, 0);
    emit_word(program, 0xff010113u);
    emit_word(program, 0x00113423u);
    emit_word(program, 0x01213023u);
    emit_word(program, 0x01050913u);
    emit_word(program, 0x00000513u);
    emit_word(program, 0x00090593u);
    emit_word(program, 0x00300613u);
    emit_word(program, 0x000016b7u);
    emit_word(program, 0x00268693u);
    emit_word(program, 0xfff00713u);
    emit_word(program, 0x00000793u);
    internal_instruction(program, ENCODER_CALL, mmap_stub, 0);
    emit_word(program, 0xfff00293u);
    internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    emit_word(program, 0x01253023u);
    emit_word(program, 0x01050513u);
    emit_word(program, 0x00013903u);
    emit_word(program, 0x00813083u);
    emit_word(program, 0x01010113u);
    emit_word(program, 0x00008067u);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    emit_word(program, 0x00000513u);
    emit_word(program, 0x00013903u);
    emit_word(program, 0x00813083u);
    emit_word(program, 0x01010113u);
    emit_word(program, 0x00008067u);
}

static void emit_bsd_release(InternalProgram *program) {
    int munmap_stub = bsd_riscv64_import_label(program, "_munmap");
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->release_array_label, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    emit_word(program, 0xff050513u);
    emit_word(program, 0x00053583u);
    internal_instruction(program, ENCODER_JUMP, munmap_stub, 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    emit_word(program, 0x00008067u);
}

static void emit_bsd_read_byte(InternalProgram *program) {
    int read_stub = bsd_riscv64_import_label(program, "_read");
    int fail = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->read_input_byte_label, 0);
    emit_word(program, 0xff010113u);
    emit_word(program, 0x00113423u);
    emit_word(program, 0x00000513u);
    emit_word(program, 0x00010593u);
    emit_word(program, 0x00100613u);
    internal_instruction(program, ENCODER_CALL, read_stub, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_LESS_EQUAL);
    emit_word(program, 0x00014503u);
    emit_word(program, 0x00813083u);
    emit_word(program, 0x01010113u);
    emit_word(program, 0x00008067u);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    emit_word(program, 0xfff00513u);
    emit_word(program, 0x00813083u);
    emit_word(program, 0x01010113u);
    emit_word(program, 0x00008067u);
}

void bsd_riscv64_runtime(InternalProgram *program) {
    if (program->writes) {
        emit_bsd_stdout(program);
    }
    if (program->decimal_label != 0) {
        internal_riscv64_decimal(program);
    }
    if (program->riscv64_text_length_label != 0) {
        internal_riscv64_text_length(program);
    }
    if (program->bounds_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->bounds_fault_label, 0);
        internal_instruction(program, ENCODER_TRAP, 0, 0);
    }
    if (program->allocate_array_label != 0) {
        emit_bsd_alloc(program);
    }
    if (program->release_array_label != 0) {
        emit_bsd_release(program);
    }
    if (program->read_input_byte_label != 0) {
        emit_bsd_read_byte(program);
    }
}
#endif
