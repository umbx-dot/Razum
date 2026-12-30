#include "codegen/linux_dyn/linux_dyn.h"

#include <string.h>

#include "codegen/bsd/bsd.h"
#include "common/arena.h"

static uint32_t add_str(TextBuffer *strtab, const char *s) {
    uint32_t off = (uint32_t)strtab->length;
    text_append_bytes(strtab, s, strlen(s) + 1u);
    return off;
}

static size_t collect_needed(const char *const *dlls, size_t import_count, const char **needed) {
    size_t count = 0u;
    for (size_t i = 0; i < import_count; i++) {
        const char *soname = linux_dyn_map_soname(dlls[i]);
        bool seen = false;
        for (size_t j = 0; j < count; j++) {
            if (strcmp(needed[j], soname) == 0) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            needed[count++] = soname;
        }
    }
    return count;
}

TextBuffer linux_dyn_build_elf64(const uint8_t *pe, size_t pe_len,
                                 const char *const *dlls, const char *const *syms,
                                 const uint32_t *slots, size_t import_count,
                                 const uint32_t *rebase_data_offsets, size_t rebase_count) {
    if (pe == NULL || pe_len < 0x100u) {
        return (TextBuffer){0};
    }
    uint32_t pe_off = bsd_rd32(pe + 0x3cu);
    if (pe_off + 24u > pe_len) {
        return (TextBuffer){0};
    }
    uint16_t nsecs = bsd_rd16(pe + pe_off + 6u);
    uint16_t opt_size = bsd_rd16(pe + pe_off + 20u);
    uint32_t opt_off = pe_off + 24u;
    uint32_t sec_off = opt_off + opt_size;
    if (sec_off + (uint32_t)nsecs * 40u > pe_len || opt_size < 216u) {
        return (TextBuffer){0};
    }
    uint32_t iat_rva = bsd_rd32(pe + opt_off + 208u);
    uint64_t text_rva = 0, text_size = 0, rodata_rva = 0, rodata_size = 0;
    const uint8_t *text_bytes = NULL, *rodata_bytes = NULL, *data_raw = NULL;
    uint64_t rw_start = 0, rw_end = 0, data_sec_rva = 0;
    uint32_t data_raw_len = 0;
    for (uint16_t i = 0; i < nsecs; i++) {
        const uint8_t *s = pe + sec_off + (uint32_t)i * 40u;
        uint32_t vsize = bsd_rd32(s + 8u);
        uint32_t vaddr = bsd_rd32(s + 12u);
        uint32_t rsize = bsd_rd32(s + 16u);
        uint32_t rptr = bsd_rd32(s + 20u);
        if (memcmp(s, ".text\0\0\0", 8) == 0) {
            text_rva = vaddr;
            text_bytes = pe + rptr;
            text_size = vsize;
        } else if (memcmp(s, ".rdata\0\0", 8) == 0) {
            rodata_rva = vaddr;
            rodata_bytes = pe + rptr;
            rodata_size = vsize;
        } else if (memcmp(s, ".data\0\0\0", 8) == 0) {
            data_sec_rva = vaddr;
            data_raw = pe + rptr;
            data_raw_len = rsize < vsize ? rsize : vsize;
            if (rw_start == 0 || vaddr < rw_start) { rw_start = vaddr; }
            if (vaddr + vsize > rw_end) { rw_end = vaddr + vsize; }
        } else if (memcmp(s, ".bss\0\0\0\0", 8) == 0 || memcmp(s, ".idata\0\0", 8) == 0) {
            if (rw_start == 0 || vaddr < rw_start) { rw_start = vaddr; }
            if (vaddr + vsize > rw_end) { rw_end = vaddr + vsize; }
        }
    }
    if (text_bytes == NULL || rw_start == 0 || iat_rva < rw_start) {
        return (TextBuffer){0};
    }
    const char *interp = "/lib64/ld-linux-x86-64.so.2";
    size_t interp_len = strlen(interp) + 1u;
    const uint16_t phnum = 7u;
    uint64_t interp_off = 64u + (uint64_t)phnum * 56u;
    if (interp_off + interp_len > text_rva || text_rva + text_size > rw_start) {
        return (TextBuffer){0};
    }
    const uint64_t page = 0x1000u;
    uint64_t text_seg_size = rw_start;
    uint64_t data_file = bsd_align_up(text_seg_size, page);
    uint64_t data_va = rw_start >= data_file ? bsd_align_up(rw_start, page) : data_file;
    uint64_t max_slot = import_count;
    for (size_t i = 0; i < import_count; i++) {
        uint64_t s = slots != NULL ? (uint64_t)slots[i] + 1u : (uint64_t)i + 1u;
        if (s > max_slot) { max_slot = s; }
    }
    uint64_t got_end = (uint64_t)iat_rva + max_slot * 8u;
    if (got_end > rw_end) { rw_end = got_end; }
    size_t data_seg_size = (size_t)bsd_align_up(rw_end - rw_start, page);
    if (data_seg_size == 0u) { data_seg_size = (size_t)page; }
    const char **needed = import_count > 0u ? arena_alloc(import_count * sizeof *needed) : NULL;
    size_t needed_count = collect_needed(dlls, import_count, needed);
    uint32_t *needed_offs = needed_count > 0u ? arena_alloc(needed_count * sizeof *needed_offs) : NULL;
    TextBuffer strtab = {0};
    text_append_bytes(&strtab, "", 1u);
    for (size_t i = 0; i < needed_count; i++) {
        needed_offs[i] = add_str(&strtab, needed[i]);
    }
    size_t sym_count = 1u + import_count;
    const char **sym_names = arena_alloc(sym_count * sizeof *sym_names);
    uint32_t *sym_offs = arena_alloc(sym_count * sizeof *sym_offs);
    sym_names[0] = "";
    sym_offs[0] = 0u;
    for (size_t i = 0; i < import_count; i++) {
        sym_names[1u + i] = syms[i];
        sym_offs[1u + i] = add_str(&strtab, syms[i]);
    }
    size_t strtab_size = (size_t)bsd_align_up(strtab.length, 8u);
    uint64_t dyn_file = data_file + data_seg_size;
    uint64_t dyn_va = data_va + data_seg_size;
    uint64_t hash_size = bsd_align_up((uint64_t)(2u + 2u * sym_count) * 4u, 8u);
    uint64_t str_rel = hash_size;
    uint64_t sym_rel = str_rel + strtab_size;
    uint64_t rela_rel = sym_rel + (uint64_t)sym_count * 24u;
    uint64_t total_rela = (uint64_t)(rebase_count + import_count);
    uint64_t rela_size = total_rela * 24u;
    uint64_t dynamic_rel = rela_rel + rela_size;
    uint64_t dynamic_entries = needed_count + 8u + (total_rela > 0u ? 3u : 0u) + (rebase_count > 0u ? 1u : 0u);
    uint64_t dynamic_size = dynamic_entries * 16u;
    uint64_t dyn_total = dynamic_rel + dynamic_size;
    size_t total = (size_t)(dyn_file + dyn_total);
    uint8_t *out = arena_alloc(total);
    memset(out, 0, total);
    if (text_size > 0u) { memcpy(out + text_rva, text_bytes, (size_t)text_size); }
    if (rodata_bytes != NULL && rodata_size > 0u) { memcpy(out + rodata_rva, rodata_bytes, (size_t)rodata_size); }
    if (data_raw != NULL && data_raw_len > 0u) { memcpy(out + data_file + (data_sec_rva - rw_start), data_raw, data_raw_len); }
    uint8_t *rela_ptr = out + dyn_file + rela_rel;
    size_t r = 0u;
    for (size_t i = 0; i < rebase_count; i++) {
        uint64_t rva = data_sec_rva + rebase_data_offsets[i];
        uint64_t val = bsd_rd64(out + data_file + (rva - rw_start)) - UINT64_C(0x140000000);
        bsd_w64(out + data_file + (rva - rw_start), val);
        bsd_w64(rela_ptr + r * 24u + 0u, rva);
        bsd_w64(rela_ptr + r * 24u + 8u, 8u);
        bsd_w64(rela_ptr + r * 24u + 16u, val);
        r++;
    }
    for (size_t i = 0; i < import_count; i++) {
        uint64_t slot = slots != NULL ? (uint64_t)slots[i] : (uint64_t)i;
        bsd_w64(rela_ptr + r * 24u + 0u, (uint64_t)iat_rva + slot * 8u);
        bsd_w64(rela_ptr + r * 24u + 8u, ((1u + (uint64_t)i) << 32) | 6u);
        bsd_w64(rela_ptr + r * 24u + 16u, 0u);
        r++;
    }
    bsd_emit_hash_table(out + dyn_file, sym_names, sym_count);
    memcpy(out + dyn_file + str_rel, strtab.data, strtab.length);
    uint8_t *sym_ptr = out + dyn_file + sym_rel;
    for (size_t i = 0; i < import_count; i++) {
        bsd_emit_sym(sym_ptr + (1u + i) * 24u, sym_offs[1u + i], 0x12u, 0u, 0u);
    }
    uint8_t *d = out + dyn_file + dynamic_rel;
    for (size_t i = 0; i < needed_count; i++) { d = bsd_put_dyn(d, 1u, needed_offs[i]); }
    d = bsd_put_dyn(d, 4u, dyn_va);
    d = bsd_put_dyn(d, 5u, dyn_va + str_rel);
    d = bsd_put_dyn(d, 6u, dyn_va + sym_rel);
    d = bsd_put_dyn(d, 10u, strtab_size);
    d = bsd_put_dyn(d, 11u, 24u);
    if (total_rela > 0u) {
        d = bsd_put_dyn(d, 7u, dyn_va + rela_rel);
        d = bsd_put_dyn(d, 8u, rela_size);
        d = bsd_put_dyn(d, 9u, 24u);
    }
    if (rebase_count > 0u) { d = bsd_put_dyn(d, 0x6ffffff9u, rebase_count); }
    d = bsd_put_dyn(d, 30u, 8u);
    d = bsd_put_dyn(d, 0x6ffffffbu, 0x08000001u);
    bsd_put_dyn(d, 0u, 0u);
    memcpy(out + interp_off, interp, interp_len);
    memcpy(out, "\x7f""ELF\x02\x01\x01\x00", 8);
    bsd_w16(out + 16u, 3u);
    bsd_w16(out + 18u, 62u);
    bsd_w32(out + 20u, 1u);
    bsd_w64(out + 24u, 0x1000u);
    bsd_w64(out + 32u, 64u);
    bsd_w16(out + 52u, 64u);
    bsd_w16(out + 54u, 56u);
    bsd_w16(out + 56u, phnum);
    bsd_w16(out + 58u, 64u);
    uint8_t *ph = out + 64u;
    ph = bsd_put_phdr(ph, 6u, 4u, 64u, 64u, (uint64_t)phnum * 56u, (uint64_t)phnum * 56u, 8u);
    ph = bsd_put_phdr(ph, 3u, 4u, interp_off, interp_off, interp_len, interp_len, 1u);
    ph = bsd_put_phdr(ph, 1u, 5u, 0u, 0u, text_seg_size, text_seg_size, page);
    ph = bsd_put_phdr(ph, 1u, 6u, data_file, data_va, data_seg_size, data_seg_size, page);
    ph = bsd_put_phdr(ph, 1u, 6u, dyn_file, dyn_va, dyn_total, dyn_total, page);
    ph = bsd_put_phdr(ph, 2u, 6u, dyn_file + dynamic_rel, dyn_va + dynamic_rel, dynamic_size, dynamic_size, 8u);
    bsd_put_phdr(ph, 0x6474e551u, 6u, 0u, 0u, 0u, 0u, 16u);
    return (TextBuffer){.data = (char *)out, .length = total, .capacity = total};
}
