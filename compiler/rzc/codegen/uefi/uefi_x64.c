#include "codegen/uefi/uefi.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

#include "codegen/internal/generated_assembly.h"
#include "common/arena.h"

void uefi_x64_emit_entry(GeneratedAssembly *assembly, int main_label, int flush_label,
                         bool arguments, bool void_main) {
    GeneratedOperand handle_slot = {
        .kind = GENERATED_MEMORY,
        .width = 8,
        .symbol = generated_label(assembly, "rz@uefi_image_handle")->value + 1,
    };
    GeneratedOperand table_slot = {
        .kind = GENERATED_MEMORY,
        .width = 8,
        .symbol = generated_label(assembly, "rz@uefi_system_table")->value + 1,
    };
    generated_modrm(&assembly->program, 0x89, ENCODER_RCX, handle_slot, 0, 0);
    generated_modrm(&assembly->program, 0x89, ENCODER_RDX, table_slot, 0, 0);
    if (arguments) {
        internal_instruction(&assembly->program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        internal_instruction(&assembly->program, ENCODER_ZERO_REG32, ENCODER_RDX, 0);
    }
    internal_instruction(&assembly->program, ENCODER_SUB_RSP, 0, 40);
    internal_instruction(&assembly->program, ENCODER_CALL, main_label, 0);
    if (void_main) {
        internal_instruction(&assembly->program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    }
    if (flush_label >= 0) {
        internal_instruction(&assembly->program, ENCODER_STORE_STACK64, ENCODER_RAX, 32);
        internal_instruction(&assembly->program, ENCODER_CALL, flush_label, 0);
        GeneratedOperand saved = {.kind = GENERATED_MEMORY, .reg = ENCODER_RSP, .displacement = 32, .width = 8};
        generated_modrm(&assembly->program, 0x8b, ENCODER_RAX, saved, 0, 0);
    }
    internal_instruction(&assembly->program, ENCODER_ADD_RSP, 0, 40);
    internal_instruction(&assembly->program, ENCODER_RET, 0, 0);
}

TextBuffer uefi_x64_convert_pe(const GeneratedAssembly *assembly, const TextBuffer *pe) {
    size_t icount = assembly->program.instructions.length / sizeof(EncoderInstruction);
    const EncoderInstruction *insns = (const EncoderInstruction *)assembly->program.instructions.data;
    size_t rcount = 0;
    for (size_t i = 0; i < icount; i++) {
        rcount += insns[i].operation == ENCODER_DATA_POINTER;
    }
    uint32_t *offsets = rcount > 0 ? arena_alloc(rcount * sizeof *offsets) : NULL;
    size_t r = 0;
    for (size_t i = 0; i < icount; i++) {
        if (insns[i].operation == ENCODER_DATA_POINTER) {
            offsets[r++] = insns[i].second;
        }
    }
    return uefi_pe64_to_efi(0x8664u, (const uint8_t *)pe->data, pe->length, offsets, rcount);
}

static bool is_darwin_asm(const char *origin) {
    if (origin == NULL) {
        return false;
    }
    return strstr(origin, "/assembly/darwin/") != NULL || strstr(origin, "\\assembly\\darwin\\") != NULL ||
           strstr(origin, "/assembly/output_state.data.asm") != NULL ||
           strstr(origin, "/assembly/flush.asm") != NULL ||
           strcmp(origin, "<rzc>/one thread") == 0;
}

void uefi_x64_filter_units(PointerList *units) {
    int out = 0;
    for (int i = 0; i < units->count; i++) {
        const AsmUnit *u = LIST_AT(*units, AsmUnit, i);
        if (!is_darwin_asm(u->origin)) {
            units->items[out++] = units->items[i];
        }
    }
    units->count = out;
    static AsmUnit core_unit;
    static AsmUnit data_unit;
    static AsmUnit uefi_unit;
    static AsmUnit sys_unit;
    core_unit = (AsmUnit){.origin = "<rzc>/uefi/core.asm", .text = uefi_x64_core_asm()};
    data_unit = (AsmUnit){.origin = "<rzc>/uefi/state.data.asm", .text = uefi_x64_data_asm()};
    uefi_unit = (AsmUnit){.origin = "<rzc>/uefi/uefi.asm", .text = uefi_x64_uefi_asm()};
    sys_unit = (AsmUnit){.origin = "<rzc>/uefi/sys.asm", .text = uefi_x64_sys_asm()};
    arena_list_push(units, &core_unit);
    arena_list_push(units, &data_unit);
    arena_list_push(units, &uefi_unit);
    arena_list_push(units, &sys_unit);
}
#endif
