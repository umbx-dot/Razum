#include "codegen/uefi/uefi.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static void put_u32(char *p, uint32_t v) {
    p[0] = (char)v;
    p[1] = (char)(v >> 8);
    p[2] = (char)(v >> 16);
    p[3] = (char)(v >> 24);
}

static void b1(TextBuffer *b, uint8_t v) {
    char c = (char)v;
    text_append_bytes(b, &c, 1);
}

static void b2(TextBuffer *b, uint16_t v) {
    uint8_t d[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
    text_append_bytes(b, (const char *)d, 2);
}

static void b4(TextBuffer *b, uint32_t v) {
    uint8_t d[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    text_append_bytes(b, (const char *)d, 4);
}

static void b8(TextBuffer *b, uint64_t v) {
    b4(b, (uint32_t)v);
    b4(b, (uint32_t)(v >> 32));
}

static uint32_t align_up(uint32_t v, uint32_t a) {
    return (v + a - 1u) & ~(a - 1u);
}

static void pad_to(TextBuffer *b, size_t target) {
    while (b->length < target) {
        b1(b, 0);
    }
}

static int cmp_u32(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a;
    uint32_t y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

void uefi_build_reloc(TextBuffer *sec, const uint32_t *reloc_rvas, size_t reloc_count) {
    if (reloc_count == 0) {
        b4(sec, 0x1000u);
        b4(sec, 8u);
        return;
    }
    uint32_t *sorted = arena_alloc(reloc_count * sizeof *sorted);
    memcpy(sorted, reloc_rvas, reloc_count * sizeof *sorted);
    qsort(sorted, reloc_count, sizeof *sorted, cmp_u32);
    size_t i = 0;
    while (i < reloc_count) {
        uint32_t page = sorted[i] & ~0xFFFu;
        uint32_t block_off = (uint32_t)sec->length;
        b4(sec, page);
        b4(sec, 0);
        size_t n = 0;
        while (i < reloc_count && (sorted[i] & ~0xFFFu) == page) {
            if (i == 0 || sorted[i] != sorted[i - 1]) {
                b2(sec, (uint16_t)(0xA000u | (sorted[i] & 0xFFFu)));
                n++;
            }
            i++;
        }
        if ((n & 1u) != 0) {
            b2(sec, 0);
            n++;
        }
        put_u32(sec->data + block_off + 4, (uint32_t)(8u + n * 2u));
    }
}

static void emit_section(TextBuffer *pe, const char name[8], uint32_t vsize,
                         uint32_t va, uint32_t rsize, uint32_t rptr, uint32_t chars) {
    text_append_bytes(pe, name, 8);
    b4(pe, vsize);
    b4(pe, va);
    b4(pe, rsize);
    b4(pe, rptr);
    b4(pe, 0);
    b4(pe, 0);
    b2(pe, 0);
    b2(pe, 0);
    b4(pe, chars);
}

TextBuffer uefi_build_pe(const UefiPeInput *in) {
    const uint32_t sect_align = 0x1000u;
    const uint32_t file_align = 0x200u;
    const uint32_t hdr_size = 0x400u;
    uint32_t text_min_end = align_up(in->text_rva + (uint32_t)in->text_size, sect_align);
    uint32_t data_rva = in->data_rva >= text_min_end ? in->data_rva : text_min_end;
    uint32_t text_vsize = data_rva - in->text_rva;
    uint32_t text_fsize = align_up((uint32_t)in->text_size, file_align);
    bool has_data = in->data_memsz > 0 || in->data_filesz > 0;
    uint32_t data_vsize = has_data ? align_up((uint32_t)(in->data_pad + in->data_memsz), 8u) : 0u;
    if (has_data && data_vsize == 0) {
        data_vsize = 16u;
    }
    uint32_t data_raw_len = in->data_filesz > 0 ? (uint32_t)(in->data_pad + in->data_filesz) : 0u;
    uint32_t data_fsize = data_raw_len > 0 ? align_up(data_raw_len, file_align) : 0u;
    uint32_t reloc_rva = data_rva + (has_data ? align_up(data_vsize, sect_align) : 0u);
    TextBuffer reloc = {0};
    uefi_build_reloc(&reloc, in->reloc_rvas, in->reloc_count);
    uint32_t reloc_vsize = (uint32_t)reloc.length;
    uint32_t reloc_fsize = align_up(reloc_vsize, file_align);
    uint32_t size_of_image = reloc_rva + align_up(reloc_vsize, sect_align);
    uint16_t num_sects = (uint16_t)(2u + (has_data ? 1u : 0u));
    uint32_t text_foff = hdr_size;
    uint32_t data_foff = data_fsize > 0 ? text_foff + text_fsize : 0u;
    uint32_t reloc_foff = text_foff + text_fsize + data_fsize;
    TextBuffer pe = {0};
    b2(&pe, 0x5A4Du);
    pad_to(&pe, 60);
    b4(&pe, 0x80u);
    pad_to(&pe, 0x80u);
    b4(&pe, 0x00004550u);
    b2(&pe, in->machine);
    b2(&pe, num_sects);
    b4(&pe, 0);
    b4(&pe, 0);
    b4(&pe, 0);
    b2(&pe, 240u);
    b2(&pe, 0x0022u);
    b2(&pe, 0x020Bu);
    b1(&pe, 14);
    b1(&pe, 0);
    b4(&pe, text_fsize);
    b4(&pe, data_fsize + reloc_fsize);
    b4(&pe, 0);
    b4(&pe, in->entry_rva);
    b4(&pe, in->text_rva);
    b8(&pe, in->image_base);
    b4(&pe, sect_align);
    b4(&pe, file_align);
    b2(&pe, 0);
    b2(&pe, 0);
    b2(&pe, 0);
    b2(&pe, 0);
    b2(&pe, 0);
    b2(&pe, 0);
    b4(&pe, 0);
    b4(&pe, size_of_image);
    b4(&pe, hdr_size);
    b4(&pe, 0);
    b2(&pe, 10u);
    b2(&pe, 0x0160u);
    b8(&pe, 0x100000ULL);
    b8(&pe, 0x1000ULL);
    b8(&pe, 0x100000ULL);
    b8(&pe, 0x1000ULL);
    b4(&pe, 0);
    b4(&pe, 16u);
    for (int i = 0; i < 16; i++) {
        if (i == 5) {
            b4(&pe, reloc_rva);
            b4(&pe, reloc_vsize);
        } else {
            b4(&pe, 0);
            b4(&pe, 0);
        }
    }
    emit_section(&pe, ".text\0\0\0", text_vsize, in->text_rva, text_fsize, text_foff, 0x60000020u);
    if (has_data) {
        emit_section(&pe, ".data\0\0\0", data_vsize, data_rva, data_fsize, data_foff, 0xC0000040u);
    }
    emit_section(&pe, ".reloc\0\0", reloc_vsize, reloc_rva, reloc_fsize, reloc_foff, 0x42000040u);
    pad_to(&pe, text_foff);
    text_append_bytes(&pe, (const char *)in->text_bytes, in->text_size);
    pad_to(&pe, text_foff + text_fsize);
    if (data_fsize > 0) {
        for (uint32_t i = 0; i < in->data_pad; i++) {
            b1(&pe, 0);
        }
        text_append_bytes(&pe, (const char *)in->data_bytes, in->data_filesz);
        pad_to(&pe, data_foff + data_fsize);
    }
    text_append_bytes(&pe, reloc.data, reloc.length);
    pad_to(&pe, reloc_foff + reloc_fsize);
    free(reloc.data);
    return pe;
}
