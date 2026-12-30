#include "codegen/winarm64/winarm64_full.h"

#ifdef RAZUM_ARM64_ENCODER
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static void append_u8(TextBuffer *b, uint8_t v) {
    char c = (char)v;
    text_append_bytes(b, &c, 1);
}

static void append_u16(TextBuffer *b, uint16_t v) {
    uint8_t d[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
    text_append_bytes(b, (const char *)d, 2);
}

static void append_u32(TextBuffer *b, uint32_t v) {
    uint8_t d[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    text_append_bytes(b, (const char *)d, 4);
}

static void put_u32(char *p, uint32_t v) {
    p[0] = (char)v;
    p[1] = (char)(v >> 8);
    p[2] = (char)(v >> 16);
    p[3] = (char)(v >> 24);
}

static int cmp_export(const void *a, const void *b) {
    return strcmp(((const WinArm64Export *)a)->name, ((const WinArm64Export *)b)->name);
}

void winarm64_build_edata(TextBuffer *sec, uint32_t sec_rva, const char *dll_name,
                          const WinArm64Export *exports, size_t export_count,
                          uint32_t *exp_rva, uint32_t *exp_size) {
    if (dll_name == NULL || export_count == 0) {
        *exp_rva = 0;
        *exp_size = 0;
        return;
    }
    WinArm64Export *sorted = arena_alloc(export_count * sizeof *sorted);
    memcpy(sorted, exports, export_count * sizeof *sorted);
    qsort(sorted, export_count, sizeof *sorted, cmp_export);
    *exp_rva = sec_rva;
    for (int i = 0; i < 40; i++) {
        append_u8(sec, 0);
    }
    uint32_t eat_off = (uint32_t)sec->length;
    for (size_t i = 0; i < export_count; i++) {
        append_u32(sec, sorted[i].rva);
    }
    uint32_t npt_off = (uint32_t)sec->length;
    for (size_t i = 0; i < export_count; i++) {
        append_u32(sec, 0);
    }
    uint32_t ord_off = (uint32_t)sec->length;
    for (size_t i = 0; i < export_count; i++) {
        append_u16(sec, (uint16_t)i);
    }
    uint32_t dname_rva = sec_rva + (uint32_t)sec->length;
    text_append_bytes(sec, dll_name, strlen(dll_name) + 1u);
    for (size_t i = 0; i < export_count; i++) {
        uint32_t nrva = sec_rva + (uint32_t)sec->length;
        text_append_bytes(sec, sorted[i].name, strlen(sorted[i].name) + 1u);
        put_u32(sec->data + npt_off + i * 4u, nrva);
    }
    *exp_size = (uint32_t)sec->length;
    put_u32(sec->data + 12, dname_rva);
    put_u32(sec->data + 16, 1u);
    put_u32(sec->data + 20, (uint32_t)export_count);
    put_u32(sec->data + 24, (uint32_t)export_count);
    put_u32(sec->data + 28, sec_rva + eat_off);
    put_u32(sec->data + 32, sec_rva + npt_off);
    put_u32(sec->data + 36, sec_rva + ord_off);
}

static int cmp_u32(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a;
    uint32_t y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

void winarm64_build_reloc(TextBuffer *sec, const uint32_t *reloc_rvas, size_t reloc_count) {
    if (reloc_count == 0) {
        return;
    }
    uint32_t *sorted = arena_alloc(reloc_count * sizeof *sorted);
    memcpy(sorted, reloc_rvas, reloc_count * sizeof *sorted);
    qsort(sorted, reloc_count, sizeof *sorted, cmp_u32);
    size_t i = 0;
    while (i < reloc_count) {
        uint32_t page = sorted[i] & ~0xFFFu;
        uint32_t block_off = (uint32_t)sec->length;
        append_u32(sec, page);
        append_u32(sec, 0);
        size_t n = 0;
        while (i < reloc_count && (sorted[i] & ~0xFFFu) == page) {
            if (i == 0 || sorted[i] != sorted[i - 1]) {
                append_u16(sec, (uint16_t)(0xA000u | (sorted[i] & 0xFFFu)));
                n++;
            }
            i++;
        }
        if ((n & 1u) != 0) {
            append_u16(sec, 0);
            n++;
        }
        put_u32(sec->data + block_off + 4, (uint32_t)(8u + n * 2u));
    }
}
#endif
