#include "codegen/darwin/darwin.h"
#include "codegen/internal/generated_assembly.h"

#include <string.h>

#include "common/arena.h"

#ifdef RAZUM_INTERNAL_ENCODER
void darwin_x64_emit_entry(GeneratedAssembly *assembly, int main_label, int flush_label, int exit_index,
                           bool arguments, bool void_main, bool environment) {
    if (environment) {
        GeneratedOperand slot = {.kind = GENERATED_MEMORY, .width = 8,
                                 .symbol = generated_label(assembly, "rz@environment")->value + 1};
        generated_modrm(&assembly->program, 0x89, ENCODER_RDX, slot, 0, 0);
    }
    if (arguments) {
        internal_instruction(&assembly->program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RSI);
        internal_instruction(&assembly->program, ENCODER_MOV_REG64, ENCODER_RDX, ENCODER_RDI);
    }
    internal_instruction(&assembly->program, ENCODER_SUB_RSP, 0, 40);
    internal_instruction(&assembly->program, ENCODER_CALL, main_label, 0);
    if (void_main) {
        internal_instruction(&assembly->program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    }
    if (flush_label >= 0) {
        internal_instruction(&assembly->program, ENCODER_STORE_STACK32, ENCODER_RAX, 32);
        internal_instruction(&assembly->program, ENCODER_CALL, flush_label, 0);
        internal_instruction(&assembly->program, ENCODER_LOAD_STACK32, ENCODER_RAX, 32);
    }
    internal_instruction(&assembly->program, ENCODER_MOV_REG32, ENCODER_RDI, ENCODER_RAX);
    internal_instruction(&assembly->program, ENCODER_CALL_IMPORT, exit_index, 0);
}

TextBuffer darwin_x64_convert_pe(const GeneratedAssembly *assembly, Target target, const TextBuffer *pe) {
    size_t count = (size_t)assembly->imports->count;
    const char **syms = arena_alloc((count > 0 ? count : 1u) * sizeof *syms);
    const char **extra = arena_alloc((count > 0 ? count : 1u) * sizeof *extra);
    uint8_t *ordinals = arena_alloc((count > 0 ? count : 1u) * sizeof *ordinals);
    size_t extra_count = 0u;
    for (size_t i = 0; i < count; i++) {
        const char *ref = LIST_AT(*assembly->imports, const char, (int)i);
        const char *sep = strchr(ref, '@');
        const char *dll = sep != NULL ? arena_copy_text(ref, (size_t)(sep - ref)) : "libSystem";
        const char *raw = sep != NULL ? sep + 1 : ref;
        syms[i] = darwin_c_symbol(raw);
        const char *path = darwin_map_dylib(dll);
        if (strcmp(path, "/usr/lib/libSystem.B.dylib") == 0) {
            ordinals[i] = 1u;
        } else {
            size_t found = extra_count;
            for (size_t j = 0; j < extra_count; j++) {
                if (strcmp(extra[j], path) == 0) {
                    found = j;
                    break;
                }
            }
            if (found == extra_count) {
                extra[extra_count++] = path;
            }
            ordinals[i] = (uint8_t)(2u + found);
        }
    }
    size_t icount = assembly->program.instructions.length / sizeof(EncoderInstruction);
    const EncoderInstruction *insns = (const EncoderInstruction *)assembly->program.instructions.data;
    size_t rcount = 0;
    for (size_t i = 0; i < icount; i++) {
        rcount += insns[i].operation == ENCODER_DATA_POINTER;
    }
    uint32_t *rebases = rcount > 0 ? arena_alloc(rcount * sizeof *rebases) : NULL;
    size_t r = 0;
    for (size_t i = 0; i < icount; i++) {
        if (insns[i].operation == ENCODER_DATA_POINTER) {
            rebases[r++] = insns[i].second;
        }
    }
    return darwin_pe64_to_macho_ex(target, NULL, (const uint8_t *)pe->data, pe->length, syms, count,
                                   extra, extra_count, ordinals, rebases, rcount, NULL, 0);
}
#endif

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd64(const uint8_t *p) {
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

static uint64_t align_up(uint64_t v, uint64_t a) {
    return (v + a - 1u) & ~(a - 1u);
}

TextBuffer darwin_pe64_to_macho_ex(Target target, const char *dylib_name, const uint8_t *pe, size_t pe_len,
                                   const char *const *imports, size_t import_count,
                                   const char *const *extra_dylibs, size_t extra_dylib_count,
                                   const uint8_t *import_ordinals,
                                   const uint32_t *rebase_data_offsets, size_t rebase_count,
                                   const MachOExport *exports, size_t export_count) {
    if (pe == NULL || pe_len < 0x100u) {
        return (TextBuffer){0};
    }
    uint32_t pe_off = rd32(pe + 0x3cu);
    if (pe_off + 24u > pe_len) {
        return (TextBuffer){0};
    }
    uint16_t nsecs = rd16(pe + pe_off + 6u);
    uint16_t opt_size = rd16(pe + pe_off + 20u);
    uint32_t opt_off = pe_off + 24u;
    uint32_t sec_off = opt_off + opt_size;
    if (sec_off + (uint32_t)nsecs * 40u > pe_len || opt_size < 216u) {
        return (TextBuffer){0};
    }
    uint32_t iat_rva = rd32(pe + opt_off + 208u);
    MachOInput in = {0};
    in.target = target;
    in.arm64 = false;
    in.dylib_name = dylib_name;
    in.entry_off = 0x1000u;
    uint64_t rw_start = 0;
    uint64_t rw_end = 0;
    const uint8_t *data_raw_ptr = NULL;
    uint32_t data_raw_len = 0;
    for (uint16_t i = 0; i < nsecs; i++) {
        const uint8_t *s = pe + sec_off + (uint32_t)i * 40u;
        uint32_t vsize = rd32(s + 8u);
        uint32_t vaddr = rd32(s + 12u);
        uint32_t rsize = rd32(s + 16u);
        uint32_t rptr = rd32(s + 20u);
        if (memcmp(s, ".text\0\0\0", 8) == 0) {
            in.text_rva = vaddr;
            in.text_bytes = pe + rptr;
            in.text_size = vsize;
        } else if (memcmp(s, ".rdata\0\0", 8) == 0) {
            in.rodata_rva = vaddr;
            in.rodata_bytes = pe + rptr;
            in.rodata_size = vsize;
        } else if (memcmp(s, ".bss\0\0\0\0", 8) == 0) {
            if (rw_start == 0 || vaddr < rw_start) {
                rw_start = vaddr;
            }
            if (vaddr + vsize > rw_end) {
                rw_end = vaddr + vsize;
            }
        } else if (memcmp(s, ".data\0\0\0", 8) == 0) {
            in.data_sec_rva = vaddr;
            in.data_sec_size = vsize;
            data_raw_ptr = pe + rptr;
            data_raw_len = rsize < vsize ? rsize : vsize;
            if (rw_start == 0 || vaddr < rw_start) {
                rw_start = vaddr;
            }
            if (vaddr + vsize > rw_end) {
                rw_end = vaddr + vsize;
            }
        } else if (memcmp(s, ".idata\0\0", 8) == 0) {
            if (rw_start == 0 || vaddr < rw_start) {
                rw_start = vaddr;
            }
            if (vaddr + vsize > rw_end) {
                rw_end = vaddr + vsize;
            }
        }
    }
    if (in.text_bytes == NULL || rw_start == 0 || iat_rva < rw_start) {
        return (TextBuffer){0};
    }
    in.text_seg_size = rw_start;
    in.data_rva = rw_start;
    uint64_t got_end = (uint64_t)iat_rva + import_count * 8u;
    if (got_end > rw_end) {
        rw_end = got_end;
    }
    in.data_seg_size = (size_t)align_up(rw_end - rw_start, 0x1000u);
    in.data_bytes = arena_alloc(in.data_seg_size);
    memset(in.data_bytes, 0, in.data_seg_size);
    if (data_raw_ptr != NULL && data_raw_len > 0) {
        memcpy(in.data_bytes + (in.data_sec_rva - rw_start), data_raw_ptr, data_raw_len);
    }
    in.got_rva = iat_rva;
    in.got_size = import_count * 8u;
    in.imports = imports;
    in.import_count = import_count;
    in.extra_dylibs = extra_dylibs;
    in.extra_dylib_count = extra_dylib_count;
    in.import_ordinals = import_ordinals;
    size_t total_fixups = import_count + rebase_count;
    MachOFixup *fixups = total_fixups > 0 ? arena_alloc(total_fixups * sizeof *fixups) : NULL;
    size_t f = 0;
    for (size_t i = 0; i < rebase_count; i++) {
        uint64_t rva = in.data_sec_rva + rebase_data_offsets[i];
        uint64_t val = rd64(in.data_bytes + (rva - rw_start));
        uint64_t target_rva = val - UINT64_C(0x140000000);
        fixups[f++] = (MachOFixup){.rva = rva, .value = target_rva, .is_bind = false};
    }
    for (size_t i = 0; i < import_count; i++) {
        fixups[f++] = (MachOFixup){.rva = (uint64_t)iat_rva + i * 8u, .value = i, .is_bind = true};
    }
    in.fixups = fixups;
    in.fixup_count = f;
    MachOExport *resolved = NULL;
    if (export_count > 0) {
        resolved = arena_alloc(export_count * sizeof *resolved);
        uint8_t data_sect = in.rodata_size > 0 ? 3u : 2u;
        for (size_t i = 0; i < export_count; i++) {
            resolved[i] = exports[i];
            if (resolved[i].sect == 2u) {
                resolved[i].rva += in.data_sec_rva;
                resolved[i].sect = data_sect;
            }
        }
    }
    in.exports = resolved;
    in.export_count = export_count;
    return darwin_build_macho(&in);
}

TextBuffer darwin_pe64_to_macho(Target target, const char *dylib_name, const uint8_t *pe, size_t pe_len,
                                const char *const *imports, size_t import_count,
                                const uint32_t *rebase_data_offsets, size_t rebase_count,
                                const MachOExport *exports, size_t export_count) {
    return darwin_pe64_to_macho_ex(target, dylib_name, pe, pe_len, imports, import_count,
                                   NULL, 0u, NULL, rebase_data_offsets, rebase_count, exports, export_count);
}
