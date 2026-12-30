#include "codegen/win32_full/win32_full.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <string.h>

static bool is_dword_param_override(const char *dll, const char *name, int index) {
    if (strcmp(dll, "kernel32.dll") == 0) {
        if ((strcmp(name, "VirtualAlloc") == 0 && index == 1) ||
            (strcmp(name, "VirtualFree") == 0 && index == 1) ||
            (strcmp(name, "HeapAlloc") == 0 && index == 2) ||
            (strcmp(name, "GlobalAlloc") == 0 && index == 1) ||
            (strcmp(name, "CreateThread") == 0 && index == 1) ||
            (strcmp(name, "SetThreadAffinityMask") == 0 && index == 1) ||
            (strcmp(name, "CreateIoCompletionPort") == 0 && index == 2) ||
            (strcmp(name, "PostQueuedCompletionStatus") == 0 && index == 2)) {
            return true;
        }
    }
    if (strcmp(dll, "user32.dll") == 0 &&
        (strcmp(name, "DefWindowProcA") == 0 || strcmp(name, "DefWindowProcW") == 0) &&
        index == 2) {
        return true;
    }
    if (strcmp(dll, "ws2_32.dll") == 0 && strcmp(name, "inet_ntop") == 0 && index == 3) {
        return true;
    }
    return false;
}

static bool is_dword_return_override(const char *dll, const char *name) {
    return strcmp(dll, "kernel32.dll") == 0 &&
           (strcmp(name, "GlobalSize") == 0 || strcmp(name, "SetThreadAffinityMask") == 0);
}

static uint32_t param_stdcall_size(const char *dll, const char *name,
                                   const Parameter *param, int index) {
    if (param->symbol != NULL && param->symbol->is_reference) {
        return 4u;
    }
    if (param->type == TYPE_STRUCT && param->shape != NULL) {
        int size = internal_linux32_storage(param->shape);
        return size > 0 ? (uint32_t)((size + 3) & ~3) : 4u;
    }
    if ((param->type == TYPE_ULONG || param->type == TYPE_DOUBLE) &&
        !is_dword_param_override(dll, name, index)) {
        return 8u;
    }
    return 4u;
}

bool win32_full_leaf(InternalProgram *program, const InternalFunction *entry) {
    const Function *fn = entry->function;
    if (fn->is_library && win32_special_leaf(program, entry)) {
        return true;
    }
    if (fn->extern_dll == NULL) {
        return false;
    }
    const char *norm = win32_normalize_dll(fn->extern_dll);
    int stub = win32_import_label(program, norm, fn->name);
    int count = fn->parameters.count;
    uint32_t total = 0;
    for (int i = 0; i < count; i++) {
        total += param_stdcall_size(norm, fn->name, LIST_AT(fn->parameters, Parameter, i), i);
    }
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    if (total > 0) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, total);
    }
    uint32_t dst = 0;
    for (int i = 0; i < count; i++) {
        const Parameter *param = LIST_AT(fn->parameters, Parameter, i);
        uint32_t sz = param_stdcall_size(norm, fn->name, param, i);
        uint32_t src = total + 4u + (uint32_t)(count - 1 - i) * 8u;
        if (param->type == TYPE_STRUCT && (param->symbol == NULL || !param->symbol->is_reference)) {
            for (uint32_t off = 0; off < sz; off += 4u) {
                internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, src);
                if (off > 0) {
                    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, off);
                    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
                }
                internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
                internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, dst + off);
            }
        } else if (sz == 8u) {
            win32_emit_stdcall_arg(program, src, dst);
            win32_emit_stdcall_arg(program, src + 4u, dst + 4u);
        } else {
            win32_emit_stdcall_arg(program, src, dst);
        }
        dst += sz;
    }
    internal_instruction(program, ENCODER_CALL, stub, 0);
    ValueType rt = fn->return_type;
    if (rt == TYPE_LONG) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 31);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SAR, 0);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    } else if (rt == TYPE_ULONG) {
        if (is_dword_return_override(norm, fn->name)) {
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        } else {
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RDX);
        }
    } else if (rt == TYPE_BOOL || (is_integer(rt) && type_info(rt)->size < 4)) {
        internal_linux32_narrow(program, rt);
    }
    internal_instruction(program, ENCODER_RET, 0, 0);
    return true;
}
#endif
