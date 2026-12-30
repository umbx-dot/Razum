#include "codegen/bsd/bsd.h"

#include <string.h>

#include "common/arena.h"

static uint32_t add_str(TextBuffer *strtab, const char *s) {
    uint32_t off = (uint32_t)strtab->length;
    text_append_bytes(strtab, s, strlen(s) + 1u);
    return off;
}

TextBuffer bsd_build_elf64(const BsdElfInput *in) {
    if (in == NULL || in->text_bytes == NULL) {
        return (TextBuffer){0};
    }
    BsdOsSpec spec = bsd_os_spec(in->target);
    bool is_shared = in->shared_name != NULL;
    uint16_t machine = 0;
    uint64_t page = 0;
    uint32_t glob_dat = 0;
    uint32_t relative = 0;
    bsd_arch_info(in->cpu, &machine, &page, &glob_dat, &relative);
    uint16_t phnum = (uint16_t)(7u + (is_shared ? 0u : 1u) + (spec.has_randomize ? 1u : 0u));
    uint64_t interp_off = 64u + (uint64_t)phnum * 56u;
    size_t interp_len = strlen(spec.interp) + 1u;
    uint64_t note_off = bsd_align_up(interp_off + (is_shared ? 0u : interp_len), 4u);
    size_t note_namesz = strlen(spec.note_name) + 1u;
    size_t note_name_pad = (size_t)bsd_align_up(note_namesz, 4u);
    size_t note_len = 12u + note_name_pad + 4u;
    if (note_off + note_len > in->text_rva || in->text_rva + in->text_size > in->text_seg_size) {
        return (TextBuffer){0};
    }
    TextBuffer strtab = {0};
    text_append_bytes(&strtab, "", 1u);
    uint32_t needed0_off = add_str(&strtab, spec.needed0);
    uint32_t needed1_off = add_str(&strtab, spec.needed1);
    uint32_t *extra_offs = in->extra_needed_count > 0u ? arena_alloc(in->extra_needed_count * sizeof *extra_offs) : NULL;
    for (size_t i = 0; i < in->extra_needed_count; i++) {
        extra_offs[i] = add_str(&strtab, in->extra_needed[i]);
    }
    uint32_t soname_off = is_shared ? add_str(&strtab, in->shared_name) : 0u;
    size_t sym_count = 1u + in->import_count + in->export_count;
    const char **sym_names = arena_alloc(sym_count * sizeof *sym_names);
    uint32_t *sym_name_offs = arena_alloc(sym_count * sizeof *sym_name_offs);
    sym_names[0] = "";
    sym_name_offs[0] = 0u;
    for (size_t i = 0; i < in->import_count; i++) {
        sym_names[1u + i] = bsd_normalize_symbol(in->target, in->imports[i]);
        sym_name_offs[1u + i] = add_str(&strtab, sym_names[1u + i]);
    }
    for (size_t i = 0; i < in->export_count; i++) {
        sym_names[1u + in->import_count + i] = in->exports[i].name;
        sym_name_offs[1u + in->import_count + i] = add_str(&strtab, in->exports[i].name);
    }
    size_t strtab_size = (size_t)bsd_align_up(strtab.length, 8u);
    size_t rel_count = 0;
    size_t bind_count = 0;
    for (size_t i = 0; i < in->reloc_count; i++) {
        if (in->relocs[i].is_bind) { bind_count++; } else { rel_count++; }
    }
    uint64_t data_file = bsd_align_up(in->text_seg_size, page);
    uint64_t data_va = in->data_rva >= data_file ? bsd_align_up(in->data_rva, page) : data_file;
    uint64_t data_sz = bsd_align_up(in->data_seg_size > 0 ? in->data_seg_size : 16u, page);
    uint64_t dyn_file = data_file + data_sz;
    uint64_t dyn_va = data_va + data_sz;
    uint64_t hash_rel = spec.has_randomize ? 8u : 0u;
    uint64_t hash_size = bsd_align_up((uint64_t)(2u + 2u * sym_count) * 4u, 8u);
    uint64_t str_rel = hash_rel + hash_size;
    uint64_t sym_rel = str_rel + strtab_size;
    uint64_t rela_rel = sym_rel + (uint64_t)sym_count * 24u;
    uint64_t total_rela = (uint64_t)(rel_count + bind_count);
    uint64_t rela_size = total_rela * 24u;
    uint64_t dynamic_rel = rela_rel + rela_size;
    uint64_t dynamic_size = (10u + in->extra_needed_count + (is_shared ? 1u : 0u) + (total_rela > 0 ? 3u : 0u) + (rel_count > 0 ? 1u : 0u)) * 16u;
    uint64_t dyn_total = dynamic_rel + dynamic_size;
    size_t total = (size_t)(dyn_file + dyn_total);
    uint8_t *out = arena_alloc(total);
    memset(out, 0, total);
    if (in->text_size > 0) { memcpy(out + in->text_rva, in->text_bytes, in->text_size); }
    if (in->rodata_bytes != NULL && in->rodata_size > 0) { memcpy(out + in->rodata_rva, in->rodata_bytes, in->rodata_size); }
    if (in->data_bytes != NULL && in->data_seg_size > 0) { memcpy(out + data_file, in->data_bytes, in->data_seg_size); }
    uint8_t *rela_ptr = out + dyn_file + rela_rel;
    size_t r_idx = 0;
    for (size_t i = 0; i < in->reloc_count; i++) {
        if (in->relocs[i].is_bind) { continue; }
        uint64_t off = in->relocs[i].rva;
        uint64_t val = in->relocs[i].value;
        if (off >= data_va && off + 8u <= data_va + in->data_seg_size) {
            bsd_w64(out + data_file + (off - data_va), val);
        }
        bsd_w64(rela_ptr + r_idx * 24u + 0, off);
        bsd_w64(rela_ptr + r_idx * 24u + 8, relative);
        bsd_w64(rela_ptr + r_idx * 24u + 16, val);
        r_idx++;
    }
    for (size_t i = 0; i < in->reloc_count; i++) {
        if (!in->relocs[i].is_bind) { continue; }
        bsd_w64(rela_ptr + r_idx * 24u + 0, in->relocs[i].rva);
        bsd_w64(rela_ptr + r_idx * 24u + 8, ((1u + in->relocs[i].value) << 32) | (uint64_t)glob_dat);
        bsd_w64(rela_ptr + r_idx * 24u + 16, 0u);
        r_idx++;
    }
    bsd_emit_hash_table(out + dyn_file + hash_rel, sym_names, sym_count);
    memcpy(out + dyn_file + str_rel, strtab.data, strtab.length);
    uint8_t *sym_ptr = out + dyn_file + sym_rel;
    for (size_t i = 0; i < in->import_count; i++) {
        bsd_emit_sym(sym_ptr + (1u + i) * 24u, sym_name_offs[1u + i], 0x12u, 0u, 0u);
    }
    for (size_t i = 0; i < in->export_count; i++) {
        bool is_data = in->exports[i].section == 2u;
        bsd_emit_sym(sym_ptr + (1u + in->import_count + i) * 24u,
                     sym_name_offs[1u + in->import_count + i], is_data ? 0x11u : 0x12u, is_data ? 2u : 1u, in->exports[i].rva);
    }
    uint8_t *d = out + dyn_file + dynamic_rel;
    d = bsd_put_dyn(d, 1u, needed0_off);
    d = bsd_put_dyn(d, 1u, needed1_off);
    for (size_t i = 0; i < in->extra_needed_count; i++) {
        d = bsd_put_dyn(d, 1u, extra_offs[i]);
    }
    if (is_shared) { d = bsd_put_dyn(d, 14u, soname_off); }
    d = bsd_put_dyn(d, 4u, dyn_va + hash_rel);
    d = bsd_put_dyn(d, 5u, dyn_va + str_rel);
    d = bsd_put_dyn(d, 6u, dyn_va + sym_rel);
    d = bsd_put_dyn(d, 10u, strtab_size);
    d = bsd_put_dyn(d, 11u, 24u);
    if (total_rela > 0) {
        d = bsd_put_dyn(d, 7u, dyn_va + rela_rel);
        d = bsd_put_dyn(d, 8u, rela_size);
        d = bsd_put_dyn(d, 9u, 24u);
    }
    if (rel_count > 0) { d = bsd_put_dyn(d, 0x6ffffff9u, rel_count); }
    d = bsd_put_dyn(d, 30u, 8u);
    d = bsd_put_dyn(d, 0x6ffffffbu, is_shared ? 1u : 0x08000001u);
    bsd_put_dyn(d, 0u, 0u);
    if (!is_shared) { memcpy(out + interp_off, spec.interp, interp_len); }
    bsd_w32(out + note_off + 0, (uint32_t)note_namesz);
    bsd_w32(out + note_off + 4, 4u);
    bsd_w32(out + note_off + 8, spec.note_type);
    memcpy(out + note_off + 12u, spec.note_name, note_namesz);
    bsd_w32(out + note_off + 12u + note_name_pad, spec.note_desc);
    memcpy(out, "\x7f""ELF\x02\x01\x01", 7);
    out[7] = spec.osabi;
    bsd_w16(out + 16u, 3u);
    bsd_w16(out + 18u, machine);
    bsd_w32(out + 20u, 1u);
    bsd_w64(out + 24u, is_shared ? 0u : in->entry_off);
    bsd_w64(out + 32u, 64u);
    bsd_w32(out + 48u, in->e_flags);
    bsd_w16(out + 52u, 64u);
    bsd_w16(out + 54u, 56u);
    bsd_w16(out + 56u, phnum);
    bsd_w16(out + 58u, 64u);
    uint8_t *ph = out + 64u;
    ph = bsd_put_phdr(ph, 6u, 4u, 64u, 64u, (uint64_t)phnum * 56u, (uint64_t)phnum * 56u, 8u);
    if (!is_shared) { ph = bsd_put_phdr(ph, 3u, 4u, interp_off, interp_off, interp_len, interp_len, 1u); }
    ph = bsd_put_phdr(ph, 4u, 4u, note_off, note_off, note_len, note_len, 4u);
    ph = bsd_put_phdr(ph, 1u, 5u, 0u, 0u, in->text_seg_size, in->text_seg_size, page);
    ph = bsd_put_phdr(ph, 1u, 6u, data_file, data_va, data_sz, data_sz, page);
    ph = bsd_put_phdr(ph, 1u, 6u, dyn_file, dyn_va, dyn_total, dyn_total, page);
    ph = bsd_put_phdr(ph, 2u, 6u, dyn_file + dynamic_rel, dyn_va + dynamic_rel, dynamic_size, dynamic_size, 8u);
    ph = bsd_put_phdr(ph, 0x6474e551u, 6u, 0u, 0u, 0u, 0u, 16u);
    if (spec.has_randomize) { bsd_put_phdr(ph, 0x65a3db66u, 4u, dyn_file, dyn_va, 8u, 8u, 8u); }
    return (TextBuffer){.data = (char *)out, .length = total, .capacity = total};
}
