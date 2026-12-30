#include "codegen/win32_full/win32_full.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <string.h>

#include "common/arena.h"

static void put_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void b1(TextBuffer *b, uint8_t v) { char c = (char)v; text_append_bytes(b, &c, 1); }

static void b2(TextBuffer *b, uint16_t v) {
    uint8_t d[2] = {(uint8_t)v, (uint8_t)(v >> 8)}; text_append_bytes(b, (const char *)d, 2);
}

static void b4(TextBuffer *b, uint32_t v) {
    uint8_t d[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    text_append_bytes(b, (const char *)d, 4);
}

static uint32_t align_up(uint32_t v, uint32_t a) { return (v + a - 1u) & ~(a - 1u); }

static void pad_to(TextBuffer *pe, size_t target) { while (pe->length < target) { b1(pe, 0); } }

static void patch_iat_stub(uint8_t *text_buf, uint32_t stub_off, uint32_t iat_va) {
    text_buf[stub_off + 0] = 0xFFu; text_buf[stub_off + 1] = 0x25u;
    put_u32(text_buf + stub_off + 2, iat_va);
}

static void emit_section(TextBuffer *pe, const char name[8], uint32_t vsize,
                         uint32_t va, uint32_t rsize, uint32_t rptr, uint32_t chars) {
    text_append_bytes(pe, name, 8);
    b4(pe, vsize); b4(pe, va); b4(pe, rsize); b4(pe, rptr);
    b4(pe, 0); b4(pe, 0); b2(pe, 0); b2(pe, 0); b4(pe, chars);
}

TextBuffer win32_build_pe(const Win32PeInput *in) {
    const uint32_t sect_align = 0x1000u, file_align = 0x200u, hdr_size = 0x400u;
    uint32_t text_min_end = align_up(in->text_rva + (uint32_t)in->text_size, sect_align);
    uint32_t data_rva = in->data_rva >= text_min_end ? in->data_rva : text_min_end;
    uint32_t text_vsize = data_rva - in->text_rva;
    uint32_t text_fsize = align_up((uint32_t)in->text_size, file_align);
    bool has_data = in->data_memsz > 0 || in->data_filesz > 0;
    uint32_t data_vsize = has_data ? align_up((uint32_t)(in->data_pad + in->data_memsz), 8u) : 0u;
    if (has_data && data_vsize == 0) {
        data_vsize = 16u;
    }
    uint32_t data_raw_len = (in->data_filesz > 0) ? (uint32_t)(in->data_pad + in->data_filesz) : 0u;
    uint32_t data_fsize = data_raw_len > 0 ? align_up(data_raw_len, file_align) : 0u;
    uint32_t idata_rva = data_rva + (has_data ? align_up(data_vsize, sect_align) : 0u);

    TextBuffer idata = {0};
    uint32_t *iat_slots = in->import_count > 0 ? arena_alloc(in->import_count * sizeof *iat_slots) : NULL;
    uint32_t idt_size = 0, iat_rva = 0, iat_size = 0;
    win32_build_idata(&idata, idata_rva, in->imports, in->import_count, iat_slots, &idt_size, &iat_rva, &iat_size);
    uint8_t *text_buf = arena_alloc(in->text_size);
    memcpy(text_buf, in->text_bytes, in->text_size);
    for (size_t i = 0; i < in->patch_count; i++) {
        memcpy(text_buf + in->patches[i].offset, in->patches[i].bytes, in->patches[i].length);
    }
    size_t total_relocs = in->reloc_count + in->import_count;
    uint32_t *all_relocs = total_relocs > 0 ? arena_alloc(total_relocs * sizeof *all_relocs) : NULL;
    if (in->reloc_count > 0) {
        memcpy(all_relocs, in->reloc_rvas, in->reloc_count * sizeof *all_relocs);
    }
    for (size_t i = 0; i < in->import_count; i++) {
        patch_iat_stub(text_buf, in->stub_rvas[i], in->image_base + iat_slots[i]);
        all_relocs[in->reloc_count + i] = in->text_rva + in->stub_rvas[i] + 2u;
    }
    uint32_t idata_vsize = (uint32_t)idata.length;
    uint32_t idata_fsize = align_up(idata_vsize, file_align);
    uint32_t next_rva = idata_rva + align_up(idata_vsize, sect_align);

    TextBuffer edata = {0};
    uint32_t exp_rva = 0, exp_size = 0;
    bool has_edata = in->dll_name != NULL && in->export_count > 0;
    uint32_t edata_rva = next_rva;
    if (has_edata) {
        win32_build_edata(&edata, edata_rva, in->dll_name, in->exports, in->export_count, &exp_rva, &exp_size);
        next_rva += align_up((uint32_t)edata.length, sect_align);
    }
    uint32_t edata_vsize = (uint32_t)edata.length;
    uint32_t edata_fsize = has_edata ? align_up(edata_vsize, file_align) : 0u;

    TextBuffer reloc = {0};
    bool has_reloc = total_relocs > 0;
    uint32_t reloc_rva = next_rva;
    if (has_reloc) {
        win32_build_reloc(&reloc, all_relocs, total_relocs);
        next_rva += align_up((uint32_t)reloc.length, sect_align);
    }
    uint32_t reloc_vsize = (uint32_t)reloc.length;
    uint32_t reloc_fsize = has_reloc ? align_up(reloc_vsize, file_align) : 0u;

    uint16_t num_sects = (uint16_t)(2u + (has_data ? 1u : 0u) + (has_edata ? 1u : 0u) + (has_reloc ? 1u : 0u));
    uint32_t text_foff = hdr_size;
    uint32_t data_foff = data_fsize > 0 ? text_foff + text_fsize : 0u;
    uint32_t idata_foff = text_foff + text_fsize + data_fsize;
    uint32_t edata_foff = has_edata ? idata_foff + idata_fsize : 0u;
    uint32_t reloc_foff = has_reloc ? idata_foff + idata_fsize + edata_fsize : 0u;

    TextBuffer pe = {0};
    b2(&pe, 0x5A4Du); pad_to(&pe, 60); b4(&pe, 0x80u); pad_to(&pe, 0x80u);
    b4(&pe, 0x00004550u); b2(&pe, 0x014Cu); b2(&pe, num_sects);
    b4(&pe, 0); b4(&pe, 0); b4(&pe, 0); b2(&pe, 224u);
    b2(&pe, in->dll_name != NULL ? 0x2102u : 0x0102u);

    b2(&pe, 0x010Bu); b1(&pe, 14); b1(&pe, 0);
    b4(&pe, text_fsize); b4(&pe, data_fsize + idata_fsize + edata_fsize + reloc_fsize); b4(&pe, 0);
    b4(&pe, in->entry_rva); b4(&pe, in->text_rva); b4(&pe, data_rva); b4(&pe, in->image_base);
    b4(&pe, sect_align); b4(&pe, file_align);
    b2(&pe, 6); b2(&pe, 0); b2(&pe, 0); b2(&pe, 0); b2(&pe, 6); b2(&pe, 0);
    b4(&pe, 0); b4(&pe, next_rva); b4(&pe, hdr_size); b4(&pe, 0);
    b2(&pe, in->gui ? 2u : 3u); b2(&pe, 0x0140u);
    b4(&pe, 0x100000u); b4(&pe, 0x1000u); b4(&pe, 0x100000u); b4(&pe, 0x1000u);
    b4(&pe, 0); b4(&pe, 16u);

    for (int i = 0; i < 16; i++) {
        if (i == 0 && has_edata) {
            b4(&pe, exp_rva);
            b4(&pe, exp_size);
        } else if (i == 1 && in->import_count > 0 && idt_size > 0) {
            b4(&pe, idata_rva);
            b4(&pe, idt_size);
        } else if (i == 5 && has_reloc) {
            b4(&pe, reloc_rva);
            b4(&pe, reloc_vsize);
        } else if (i == 12 && in->import_count > 0 && iat_size > 0) {
            b4(&pe, iat_rva);
            b4(&pe, iat_size);
        } else {
            b4(&pe, 0);
            b4(&pe, 0);
        }
    }

    emit_section(&pe, ".text\0\0\0", text_vsize, in->text_rva, text_fsize, text_foff, 0x60000020u);
    if (has_data) {
        emit_section(&pe, ".data\0\0\0", data_vsize, data_rva, data_fsize, data_foff, 0xC0000040u);
    }
    emit_section(&pe, ".idata\0\0", idata_vsize, idata_rva, idata_fsize, idata_foff, 0x40000040u);
    if (has_edata) {
        emit_section(&pe, ".edata\0\0", edata_vsize, edata_rva, edata_fsize, edata_foff, 0x40000040u);
    }
    if (has_reloc) {
        emit_section(&pe, ".reloc\0\0", reloc_vsize, reloc_rva, reloc_fsize, reloc_foff, 0x42000040u);
    }

    pad_to(&pe, text_foff);
    text_append_bytes(&pe, (const char *)text_buf, in->text_size);
    pad_to(&pe, text_foff + text_fsize);
    if (data_fsize > 0) {
        for (uint32_t i = 0; i < in->data_pad; i++) {
            b1(&pe, 0);
        }
        text_append_bytes(&pe, (const char *)in->data_bytes, in->data_filesz);
        pad_to(&pe, data_foff + data_fsize);
    }
    text_append_bytes(&pe, idata.data, idata.length);
    pad_to(&pe, idata_foff + idata_fsize);
    if (has_edata) {
        text_append_bytes(&pe, edata.data, edata.length);
        pad_to(&pe, edata_foff + edata_fsize);
    }
    if (has_reloc) {
        text_append_bytes(&pe, reloc.data, reloc.length);
        pad_to(&pe, reloc_foff + reloc_fsize);
    }
    return pe;
}
#endif
