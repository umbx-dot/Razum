#include "codegen/android/android.h"

#include <stdbool.h>
#include <string.h>

#include "common/arena.h"

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t rd64(const uint8_t *p) { return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32); }
static void w16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void w64(uint8_t *p, uint64_t v) { w32(p, (uint32_t)v); w32(p + 4, (uint32_t)(v >> 32)); }
static uint64_t align_up(uint64_t v, uint64_t a) { return (v + a - 1u) & ~(a - 1u); }

static void put_phdr(uint8_t *p, uint32_t type, uint32_t flags, uint64_t off, uint64_t vaddr,
                     uint64_t filesz, uint64_t memsz, uint64_t align) {
    w32(p + 0, type); w32(p + 4, flags); w64(p + 8, off); w64(p + 16, vaddr);
    w64(p + 24, vaddr); w64(p + 32, filesz); w64(p + 40, memsz); w64(p + 48, align);
}

static uint8_t *put_dyn(uint8_t *p, uint64_t tag, uint64_t val) {
    w64(p + 0, tag); w64(p + 8, val);
    return p + 16;
}

typedef struct {
    uint32_t flags;
    uint64_t off, rva, filesz, memsz;
} LoadSeg;

TextBuffer android_elf64_to_pie(const uint8_t *elf, size_t len, const uint32_t *data_offsets,
                                size_t reloc_count, const char *interp, const char *needed) {
    if (elf == NULL || len < 64u || memcmp(elf, "\x7f""ELF\x02\x01\x01", 7) != 0) {
        return (TextBuffer){0};
    }
    const uint64_t elf_base = UINT64_C(0x400000);
    uint16_t machine = rd16(elf + 18u);
    bool arm64 = machine == 183u;
    uint64_t page = arm64 ? 0x10000u : 0x1000u;
    uint64_t shift = page;
    uint64_t entry_rva = rd64(elf + 24u) - elf_base;
    uint64_t phoff = rd64(elf + 32u);
    uint16_t phnum = rd16(elf + 56u);
    LoadSeg segs[4];
    int seg_count = 0;
    int rw_seg = -1;
    for (uint16_t i = 0; i < phnum && seg_count < 4; i++) {
        const uint8_t *ph = elf + phoff + (size_t)i * 56u;
        if (rd32(ph) != 1u) {
            continue;
        }
        uint32_t flags = rd32(ph + 4u);
        if (flags == 6u) {
            rw_seg = seg_count;
        }
        segs[seg_count++] = (LoadSeg){
            .flags = flags,
            .off = rd64(ph + 8u),
            .rva = rd64(ph + 16u) - elf_base,
            .filesz = rd64(ph + 32u),
            .memsz = rd64(ph + 40u),
        };
    }
    if (seg_count == 0) {
        return (TextBuffer){0};
    }
    if (rw_seg < 0) {
        reloc_count = 0;
    }
    uint64_t max_file = 0, max_va = 0;
    for (int i = 0; i < seg_count; i++) {
        uint64_t fe = shift + segs[i].off + segs[i].filesz;
        uint64_t ve = shift + segs[i].rva + segs[i].memsz;
        if (fe > max_file) { max_file = fe; }
        if (ve > max_va) { max_va = ve; }
    }
    size_t interp_len = strlen(interp) + 1u;
    size_t needed_len = strlen(needed) + 1u;
    size_t strtab_size = align_up(1u + needed_len, 8u);
    uint64_t dyn_file = align_up(max_file, page);
    uint64_t dyn_va = align_up(max_va, page);
    uint64_t hash_rel = 0;
    uint64_t str_rel = 16u;
    uint64_t sym_rel = str_rel + strtab_size;
    uint64_t rela_rel = sym_rel + 24u;
    uint64_t rela_size = (uint64_t)reloc_count * 24u;
    uint64_t dynamic_rel = rela_rel + rela_size;
    uint64_t dynamic_size = (reloc_count > 0 ? 13u : 9u) * 16u;
    uint64_t dyn_total = dynamic_rel + dynamic_size;
    size_t total = (size_t)(dyn_file + dyn_total);
    uint8_t *out = arena_alloc(total);
    memset(out, 0, total);
    for (int i = 0; i < seg_count; i++) {
        if (segs[i].filesz > 0 && segs[i].off + segs[i].filesz <= len) {
            memcpy(out + shift + segs[i].off, elf + segs[i].off, (size_t)segs[i].filesz);
        }
    }
    uint64_t rela_type = arm64 ? 1027u : 8u;
    uint8_t *rela_ptr = out + dyn_file + rela_rel;
    size_t emitted_relocs = 0;
    for (size_t i = 0; i < reloc_count; i++) {
        uint64_t off_in_rw = data_offsets[i];
        if (off_in_rw + 8u > segs[rw_seg].filesz) {
            continue;
        }
        uint64_t orig_rva = segs[rw_seg].rva + off_in_rw;
        uint64_t file_pos = shift + segs[rw_seg].off + off_in_rw;
        uint64_t orig_val = rd64(out + file_pos);
        uint64_t target_rva = shift + (orig_val - elf_base);
        w64(out + file_pos, target_rva);
        w64(rela_ptr + emitted_relocs * 24u + 0, shift + orig_rva);
        w64(rela_ptr + emitted_relocs * 24u + 8, rela_type);
        w64(rela_ptr + emitted_relocs * 24u + 16, target_rva);
        emitted_relocs++;
    }
    w32(out + dyn_file + hash_rel + 0, 1u);
    w32(out + dyn_file + hash_rel + 4, 1u);
    memcpy(out + dyn_file + str_rel + 1u, needed, needed_len);
    uint8_t *d = out + dyn_file + dynamic_rel;
    d = put_dyn(d, 1u, 1u);
    d = put_dyn(d, 4u, dyn_va + hash_rel);
    d = put_dyn(d, 5u, dyn_va + str_rel);
    d = put_dyn(d, 6u, dyn_va + sym_rel);
    d = put_dyn(d, 10u, strtab_size);
    d = put_dyn(d, 11u, 24u);
    if (emitted_relocs > 0) {
        d = put_dyn(d, 7u, dyn_va + rela_rel);
        d = put_dyn(d, 8u, (uint64_t)emitted_relocs * 24u);
        d = put_dyn(d, 9u, 24u);
        d = put_dyn(d, 0x6ffffff9u, (uint64_t)emitted_relocs);
    }
    d = put_dyn(d, 30u, 8u);
    d = put_dyn(d, 0x6ffffffbu, 0x08000001u);
    put_dyn(d, 0u, 0u);
    uint16_t out_phnum = (uint16_t)(5 + seg_count);
    uint64_t interp_off = 64u + (uint64_t)out_phnum * 56u;
    memcpy(out + interp_off, interp, interp_len);
    memcpy(out, "\x7f""ELF\x02\x01\x01\x00", 8);
    w16(out + 16u, 3u);
    w16(out + 18u, machine);
    w32(out + 20u, 1u);
    w64(out + 24u, shift + entry_rva);
    w64(out + 32u, 64u);
    w16(out + 52u, 64u);
    w16(out + 54u, 56u);
    w16(out + 56u, out_phnum);
    w16(out + 58u, 64u);
    uint8_t *ph = out + 64u;
    put_phdr(ph, 6u, 4u, 64u, 64u, (uint64_t)out_phnum * 56u, (uint64_t)out_phnum * 56u, 8u); ph += 56;
    put_phdr(ph, 3u, 4u, interp_off, interp_off, interp_len, interp_len, 1u); ph += 56;
    put_phdr(ph, 1u, segs[0].flags, 0u, 0u, shift + segs[0].filesz, shift + segs[0].memsz, page); ph += 56;
    for (int i = 1; i < seg_count; i++) {
        put_phdr(ph, 1u, segs[i].flags, shift + segs[i].off, shift + segs[i].rva, segs[i].filesz, segs[i].memsz, page);
        ph += 56;
    }
    put_phdr(ph, 1u, 6u, dyn_file, dyn_va, dyn_total, dyn_total, page); ph += 56;
    put_phdr(ph, 2u, 6u, dyn_file + dynamic_rel, dyn_va + dynamic_rel, dynamic_size, dynamic_size, 8u); ph += 56;
    put_phdr(ph, 0x6474e551u, 6u, 0u, 0u, 0u, 0u, 16u);
    return (TextBuffer){.data = (char *)out, .length = total, .capacity = total};
}
