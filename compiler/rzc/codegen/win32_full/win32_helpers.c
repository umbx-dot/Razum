#include "codegen/win32_full/win32_full.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <string.h>

#include "common/arena.h"

int win32_import_label(InternalProgram *program, const char *dll, const char *symbol) {
    const char *norm = win32_normalize_dll(dll);
    for (int i = 0; i < program->darwin_imports.count; i++) {
        const Win32Import *imp = LIST_AT(program->darwin_imports, Win32Import, i);
        if (strcmp(imp->dll, norm) == 0 && strcmp(imp->symbol, symbol) == 0) {
            return imp->label;
        }
    }
    Win32Import *imp = arena_alloc(sizeof *imp);
    imp->dll = norm;
    imp->symbol = symbol;
    imp->label = internal_label(program);
    list_push(&program->darwin_imports, imp);
    return imp->label;
}

void win32_emit_stubs(InternalProgram *program) {
    for (int i = 0; i < program->darwin_imports.count; i++) {
        const Win32Import *imp = LIST_AT(program->darwin_imports, Win32Import, i);
        internal_instruction(program, ENCODER_LABEL, imp->label, 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
    }
}

void win32_emit_dllmain(InternalProgram *program, int label) {
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RAX);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

void win32_emit_stdcall_arg(InternalProgram *program, uint32_t src_off, uint32_t dst_off) {
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, src_off);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, dst_off);
}

void win32_emit_stdcall_imm(InternalProgram *program, uint32_t value, uint32_t dst_off) {
    if (value == 0) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    } else {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, value);
    }
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, dst_off);
}

void win32_emit_stdcall_addr(InternalProgram *program, uint32_t stack_off, uint32_t dst_off) {
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, stack_off);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, dst_off);
}

static int export_return_mode(ValueType type) {
    if (type == TYPE_LONG || type == TYPE_ULONG) { return 2; }
    if (type == TYPE_FLOAT) { return 3; }
    if (type == TYPE_DOUBLE) { return 4; }
    if (type == TYPE_POINTER || type == TYPE_STRING || type == TYPE_FUNCTION) { return 5; }
    return 1;
}

bool win32_emit_export_thunk(InternalProgram *program, const Function *function,
                             int thunk_label, int body_label) {
    if (!internal_linux32_signature(function)) {
        return false;
    }
    int count = function->parameters.count;
    int frame = count == 0 ? 16 : ((count * 8 + 15) & ~15);
    internal_instruction(program, ENCODER_LABEL, thunk_label, 0);
    internal_instruction(program, ENCODER_LINUX32_THUNK, 0, (uint32_t)frame);
    int word = 0;
    for (int i = 0; i < count; i++) {
        const Parameter *param = LIST_AT(function->parameters, Parameter, i);
        int slot = (count - 1 - i) * 8;
        if (param->shape->kind == TYPE_ARRAY && param->shape->count < 0) {
            win32_emit_stdcall_arg(program, (uint32_t)(frame + 20 + word * 4), (uint32_t)slot);
            word++;
            win32_emit_stdcall_arg(program, (uint32_t)(frame + 20 + word * 4), (uint32_t)(slot + 4));
            word += 2;
        } else if (internal_linux32_wide(param->type)) {
            win32_emit_stdcall_arg(program, (uint32_t)(frame + 20 + word * 4), (uint32_t)slot);
            win32_emit_stdcall_arg(program, (uint32_t)(frame + 20 + (word + 1) * 4), (uint32_t)(slot + 4));
            word += 2;
        } else {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(frame + 20 + word * 4));
            word++;
            if (param->type == TYPE_BOOL || (is_integer(param->type) && type_info(param->type)->size < 4)) {
                internal_linux32_narrow(program, param->type);
            }
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)slot);
        }
    }
    internal_call(program, body_label);
    internal_instruction(program, ENCODER_LINUX32_THUNK, export_return_mode(function->return_type), (uint32_t)frame);
    return true;
}

void win32_rewrite_syscalls(InternalProgram *program, Win32RuntimeLabels *rt) {
    size_t count = program->instructions.length / sizeof(EncoderInstruction);
    EncoderInstruction *ins = (EncoderInstruction *)program->instructions.data;
    for (size_t i = 0; i < count; i++) {
        if (ins[i].operation == ENCODER_SYSCALL) {
            int *target = NULL;
            if (ins[i].first == 4) {
                target = ins[i].extra == 1 ? &rt->write_stderr : &rt->write_stdout;
            } else if (ins[i].first == 3) {
                target = &rt->read_stdin;
            } else if (ins[i].first == 192) {
                target = &rt->mmap_fn;
            } else if (ins[i].first == 91) {
                target = &rt->munmap_fn;
            } else if (ins[i].first == 10) {
                target = &rt->try_lock;
            } else if (ins[i].first == 11) {
                target = &rt->unlock;
            }
            if (target != NULL) {
                if (*target == 0) {
                    *target = internal_label(program);
                }
                ins[i] = (EncoderInstruction){.operation = ENCODER_CALL, .first = *target};
            }
        } else if (ins[i].operation == ENCODER_LINUX_EXIT) {
            if (rt->exit_fn == 0) {
                rt->exit_fn = internal_label(program);
            }
            ins[i] = (EncoderInstruction){.operation = ENCODER_JUMP, .first = rt->exit_fn};
        }
    }
}
#endif
