#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/target.h"
#include "common/text_buffer.h"
#include "syntax/syntax.h"

typedef struct {
    uint64_t rva;
    uint64_t value;
    bool is_bind;
} BsdReloc;

typedef struct {
    const char *name;
    uint64_t rva;
    uint8_t section;
} BsdExport;

typedef struct {
    uint8_t osabi;
    const char *interp;
    const char *needed0;
    const char *needed1;
    const char *note_name;
    uint32_t note_type;
    uint32_t note_desc;
    bool has_randomize;
} BsdOsSpec;

typedef struct {
    Target target;
    TargetCPU cpu;
    const char *shared_name;
    uint32_t e_flags;
    const uint8_t *text_bytes;
    size_t text_size;
    uint64_t text_rva;
    const uint8_t *rodata_bytes;
    size_t rodata_size;
    uint64_t rodata_rva;
    uint64_t text_seg_size;
    uint8_t *data_bytes;
    size_t data_seg_size;
    uint64_t data_rva;
    uint64_t got_rva;
    uint64_t got_size;
    uint64_t entry_off;
    const char *const *imports;
    size_t import_count;
    const char *const *extra_needed;
    size_t extra_needed_count;
    const BsdReloc *relocs;
    size_t reloc_count;
    const BsdExport *exports;
    size_t export_count;
} BsdElfInput;

static inline uint16_t bsd_rd16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static inline uint32_t bsd_rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint64_t bsd_rd64(const uint8_t *p) {
    return (uint64_t)bsd_rd32(p) | ((uint64_t)bsd_rd32(p + 4) << 32);
}
static inline void bsd_w16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}
static inline void bsd_w32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}
static inline void bsd_w64(uint8_t *p, uint64_t v) {
    bsd_w32(p, (uint32_t)v);
    bsd_w32(p + 4, (uint32_t)(v >> 32));
}
static inline uint64_t bsd_align_up(uint64_t v, uint64_t a) {
    return (v + a - 1u) & ~(a - 1u);
}

BsdOsSpec bsd_os_spec(Target target);
const char *bsd_map_soname(Target target, const char *dll);
size_t bsd_collect_extra_needed(Target target, const char *const *dlls, size_t count, const char **out);
const char *bsd_normalize_symbol(Target target, const char *raw);
uint32_t bsd_elf_hash(const char *name);
uint8_t *bsd_put_phdr(uint8_t *p, uint32_t type, uint32_t flags, uint64_t off, uint64_t vaddr,
                      uint64_t filesz, uint64_t memsz, uint64_t align);
uint8_t *bsd_put_dyn(uint8_t *p, uint64_t tag, uint64_t val);
void bsd_arch_info(TargetCPU cpu, uint16_t *machine, uint64_t *page, uint32_t *glob_dat, uint32_t *relative);
void bsd_emit_hash_table(uint8_t *hash_ptr, const char *const *sym_names, size_t sym_count);
void bsd_emit_sym(uint8_t *p, uint32_t name, uint8_t info, uint16_t shndx, uint64_t value);
TextBuffer bsd_build_elf64(const BsdElfInput *in);
TextBuffer bsd_pe64_to_elf64_ex(Target target, const char *shared_name, const uint8_t *pe, size_t pe_len,
                                const char *const *imports, size_t import_count,
                                const char *const *extra_needed, size_t extra_needed_count,
                                const uint32_t *rebase_data_offsets, size_t rebase_count,
                                const BsdExport *exports, size_t export_count);
TextBuffer bsd_pe64_to_elf64(Target target, const char *shared_name, const uint8_t *pe, size_t pe_len,
                             const char *const *imports, size_t import_count,
                             const uint32_t *rebase_data_offsets, size_t rebase_count,
                             const BsdExport *exports, size_t export_count);
TextBuffer emit_bsd_arm64_program(const Program *program, const char *shared_name, const Program *runtime,
                                  const PointerList *units, const char **listing);
TextBuffer emit_bsd_riscv64_program(const Program *program, const char *shared_name, const Program *runtime,
                                    const PointerList *units, const char **listing);
