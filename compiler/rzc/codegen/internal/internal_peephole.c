#include "codegen/internal/internal_peephole.h"

#ifdef RAZUM_INTERNAL_ENCODER
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#else
static bool is_ir_boundary(int32_t op) {
    return op == ENCODER_LABEL || op == ENCODER_DATA_LABEL || op == ENCODER_DATA_POINTER ||
           op == ENCODER_CODE_LITERAL || op == ENCODER_CODE_ALIGN ||
           op == ENCODER_BSS_SIZE || op == ENCODER_BSS_LABEL ||
           op == ENCODER_READONLY_START || op == ENCODER_READONLY_LABEL ||
           op == ENCODER_DATA_ALIGNMENT || op == ENCODER_READONLY_ALIGN ||
           op == ENCODER_OBJECT_SECTION_START || op == ENCODER_OBJECT_SECTION_BRANCH ||
           op == ENCODER_ARM64_ASM_WORD || op == ENCODER_RISCV64_ASM_WORD ||
           op == ENCODER_ARM64_EXTERNAL_BRANCH || op == ENCODER_RISCV64_EXTERNAL_BRANCH ||
           op == ENCODER_LINUX32_THUNK;
}

static bool is_same_stack_store(EncoderInstruction prev, EncoderInstruction cur) {
    if (prev.second != cur.second) {
        return false;
    }
    if (prev.operation == ENCODER_ARM64_STORE_STACK && cur.operation == ENCODER_ARM64_STORE_STACK) {
        return prev.extra == cur.extra;
    }
    if (prev.operation == ENCODER_STORE_STACK64 && cur.operation == ENCODER_STORE_STACK64) {
        return true;
    }
    return prev.operation == ENCODER_STORE_STACK32 && cur.operation == ENCODER_STORE_STACK32;
}

static void set_ir_mov(EncoderInstruction *dst, int32_t op, int32_t target, int32_t source) {
    dst->operation = op;
    dst->first = target;
    dst->second = (uint32_t)source;
    dst->fixup = 0;
    dst->extra = 0;
    dst->symbol = 0;
}

static int32_t ir_peephole_pass_c(EncoderInstruction *ins, int32_t count, int32_t is_64bit) {
    int32_t w = 0;
    bool dead = false;
    for (int32_t r = 0; r < count; r++) {
        EncoderInstruction cur = ins[r];
        int32_t op = cur.operation;
        if (dead) {
            if (!is_ir_boundary(op)) {
                continue;
            }
            dead = false;
        }
        if (op == ENCODER_JUMP && r + 1 < count && ins[r + 1].operation == ENCODER_LABEL &&
            cur.first == ins[r + 1].first) {
            continue;
        }
        if (op == ENCODER_MOV_REG64 && cur.first == (int32_t)cur.second) {
            continue;
        }
        if (is_64bit == 0 && op == ENCODER_MOV_REG32 && cur.first == (int32_t)cur.second) {
            continue;
        }
        if (w > 0) {
            EncoderInstruction prev = ins[w - 1];
            int32_t pop = prev.operation;
            if (pop == ENCODER_ZERO_REG32 && op == ENCODER_ZERO_REG32 &&
                prev.first == cur.first && prev.second == 0 && cur.second == 0) {
                continue;
            }
            if (pop == op && (op == ENCODER_MOV_REG64 || op == ENCODER_MOV_REG32)) {
                if (cur.first == prev.first && cur.second == prev.second) {
                    continue;
                }
            }
            if (pop == op && (op == ENCODER_MOV_REG64 || (is_64bit == 0 && op == ENCODER_MOV_REG32))) {
                if (cur.first == (int32_t)prev.second && (int32_t)cur.second == prev.first) {
                    continue;
                }
            }
            if (pop == ENCODER_ARM64_STORE_STACK && op == ENCODER_ARM64_LOAD_STACK &&
                prev.second == cur.second && prev.extra == cur.extra &&
                (prev.extra & 15u) == 8u && (prev.extra & 16u) == 0u) {
                if (prev.first == cur.first) {
                    continue;
                }
                if (prev.first >= 0 && prev.first < 48 && cur.first >= 0 && cur.first < 48) {
                    set_ir_mov(&cur, ENCODER_MOV_REG64, cur.first, prev.first);
                }
            } else if (pop == ENCODER_STORE_STACK64 && op == ENCODER_RISCV64_LOAD_STACK64 &&
                       prev.second == cur.second) {
                if (prev.first == cur.first) {
                    continue;
                }
                if (prev.first >= 0 && prev.first < 48 && cur.first >= 0 && cur.first < 48) {
                    set_ir_mov(&cur, ENCODER_MOV_REG64, cur.first, prev.first);
                }
            } else if (pop == ENCODER_STORE_STACK32 && op == ENCODER_LOAD_STACK32 &&
                       prev.second == cur.second) {
                if (is_64bit == 0 && prev.first == cur.first) {
                    continue;
                }
                if (prev.first != cur.first && prev.first >= 0 && prev.first < 48 &&
                    cur.first >= 0 && cur.first < 48) {
                    set_ir_mov(&cur, ENCODER_MOV_REG32, cur.first, prev.first);
                }
            } else if (is_same_stack_store(prev, cur)) {
                ins[w - 1] = cur;
                continue;
            } else if (pop == ENCODER_PUSH && op == ENCODER_POP &&
                       prev.first != 4 && cur.first != 4) {
                if (prev.first == cur.first) {
                    w--;
                    continue;
                }
                if (prev.first >= 0 && prev.first < 48 && cur.first >= 0 && cur.first < 48) {
                    int32_t mov_op = is_64bit != 0 ? ENCODER_MOV_REG64 : ENCODER_MOV_REG32;
                    set_ir_mov(&ins[w - 1], mov_op, cur.first, prev.first);
                    continue;
                }
            }
        }
        ins[w++] = cur;
        if (op == ENCODER_RET || op == ENCODER_JUMP) {
            dead = true;
        }
    }
    return w;
}
#endif

void internal_peephole_optimize(InternalProgram *program) {
    if (program == NULL || !program->optimize || program->cpu == TARGET_CPU_X64) {
        return;
    }
    size_t count = program->instructions.length / sizeof(EncoderInstruction);
    if (count == 0 || count > 0x7fffffffu) {
        return;
    }
    EncoderInstruction *ins = (EncoderInstruction *)program->instructions.data;
    int32_t is_64bit = (program->cpu == TARGET_CPU_ARM64 || program->cpu == TARGET_CPU_RISCV64) ? 1 : 0;
#ifdef RAZUM_NATIVE_FRONTEND
    int32_t arch = program->cpu == TARGET_CPU_ARM64 ? 0 : program->cpu == TARGET_CPU_RISCV64 ? 1 : 2;
    NativeIrPeepholeRequest req = {
        .instructions = (NativeIrInstruction *)ins,
        .count = (int32_t)count,
        .is_64bit = is_64bit,
        .arch = arch,
    };
    int32_t out_count = rzc_peephole_ir(&req);
#else
    int32_t out_count = ir_peephole_pass_c(ins, (int32_t)count, is_64bit);
    out_count = ir_peephole_pass_c(ins, out_count, is_64bit);
#endif
    if (out_count >= 0 && (size_t)out_count <= count) {
        program->instructions.length = (size_t)out_count * sizeof(EncoderInstruction);
    }
}
#endif
