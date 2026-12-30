#include "codegen/darwin/darwin.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static void put_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
}

static void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void put_le64(uint8_t *p, uint64_t v) {
    put_le32(p, (uint32_t)(v));
    put_le32(p + 4, (uint32_t)(v >> 32));
}

const char *darwin_map_dylib(const char *dll) {
    if (dll == NULL || dll[0] == '\0' ||
        strcmp(dll, "libc") == 0 || strcmp(dll, "c") == 0 ||
        strcmp(dll, "libm") == 0 || strcmp(dll, "m") == 0 ||
        strcmp(dll, "libSystem") == 0 || strcmp(dll, "libsystem") == 0 ||
        strcmp(dll, "libpthread") == 0 || strcmp(dll, "pthread") == 0 ||
        strcmp(dll, "libdl") == 0 || strcmp(dll, "dl") == 0 ||
        strcmp(dll, "librt") == 0 || strcmp(dll, "rt") == 0 ||
        strcmp(dll, "msvcrt") == 0) {
        return "/usr/lib/libSystem.B.dylib";
    }
    if (dll[0] == '/' || dll[0] == '@') {
        return dll;
    }
    size_t len = strlen(dll);
    bool has_lib = len >= 3u && strncmp(dll, "lib", 3) == 0;
    bool has_ext = strstr(dll, ".dylib") != NULL;
    size_t total = 9u + (has_lib ? 0u : 3u) + len + (has_ext ? 0u : 6u) + 1u;
    char *out = arena_alloc(total);
    size_t pos = 0u;
    memcpy(out + pos, "/usr/lib/", 9u); pos += 9u;
    if (!has_lib) { memcpy(out + pos, "lib", 3u); pos += 3u; }
    memcpy(out + pos, dll, len); pos += len;
    if (!has_ext) { memcpy(out + pos, ".dylib", 6u); pos += 6u; }
    out[pos] = '\0';
    return out;
}

const char *darwin_c_symbol(const char *sym) {
    if (sym == NULL || sym[0] == '\0' || sym[0] == '_') {
        return sym == NULL ? "" : sym;
    }
    size_t len = strlen(sym);
    char *out = arena_alloc(len + 2u);
    out[0] = '_';
    memcpy(out + 1u, sym, len + 1u);
    return out;
}

static int compare_fixups(const void *a, const void *b) {
    const MachOFixup *fa = (const MachOFixup *)a;
    const MachOFixup *fb = (const MachOFixup *)b;
    return fa->rva < fb->rva ? -1 : fa->rva > fb->rva ? 1 : 0;
}

TextBuffer darwin_build_fixups(const MachOInput *in, uint8_t *data_buf) {
    uint32_t page_size = in->arm64 ? 0x4000u : 0x1000u;
    size_t page_count = in->data_seg_size / page_size;
    MachOFixup *sorted = NULL;
    if (in->fixup_count > 0) {
        sorted = arena_alloc(in->fixup_count * sizeof *sorted);
        memcpy(sorted, in->fixups, in->fixup_count * sizeof *sorted);
        qsort(sorted, in->fixup_count, sizeof *sorted, compare_fixups);
    }
    uint16_t *page_starts = arena_alloc((page_count > 0 ? page_count : 1u) * sizeof *page_starts);
    for (size_t p = 0; p < page_count; p++) {
        page_starts[p] = 0xffffu;
    }
    for (size_t i = 0; i < in->fixup_count; i++) {
        uint64_t rel = sorted[i].rva - in->data_rva;
        size_t page = (size_t)(rel / page_size);
        uint16_t off = (uint16_t)(rel % page_size);
        if (page_starts[page] == 0xffffu) {
            page_starts[page] = off;
        }
        uint64_t next = 0;
        if (i + 1u < in->fixup_count) {
            uint64_t next_rel = sorted[i + 1u].rva - in->data_rva;
            if ((size_t)(next_rel / page_size) == page) {
                next = (next_rel - rel) / 4u;
            }
        }
        uint64_t word = sorted[i].is_bind
            ? ((uint64_t)1u << 63) | ((next & 0xfffu) << 51) | (sorted[i].value & 0xffffffu)
            : ((next & 0xfffu) << 51) | (sorted[i].value & UINT64_C(0xfffffffff));
        put_le64(data_buf + rel, word);
    }
    uint32_t starts_img_off = 32u;
    uint32_t seg_count = in->dylib_name != NULL ? 3u : 4u;
    uint32_t data_seg_idx = in->dylib_name != NULL ? 1u : 2u;
    uint32_t starts_img_size = (4u + 4u * seg_count + 7u) & ~7u;
    uint32_t seg_info_size = in->fixup_count > 0 ? (uint32_t)((22u + 2u * page_count + 3u) & ~3u) : 0u;
    uint32_t imports_off = (starts_img_off + starts_img_size + seg_info_size + 7u) & ~7u;
    uint32_t symbols_off = imports_off + (uint32_t)(in->import_count * 4u);
    size_t syms_size = 1u;
    for (size_t i = 0; i < in->import_count; i++) {
        syms_size += strlen(in->imports[i]) + 1u;
    }
    size_t total = (symbols_off + syms_size + 7u) & ~(size_t)7u;
    uint8_t *buf = arena_alloc(total);
    memset(buf, 0, total);
    put_le32(buf + 0, 0u);
    put_le32(buf + 4, starts_img_off);
    put_le32(buf + 8, imports_off);
    put_le32(buf + 12, symbols_off);
    put_le32(buf + 16, (uint32_t)in->import_count);
    put_le32(buf + 20, 1u);
    put_le32(buf + 24, 0u);
    uint8_t *si = buf + starts_img_off;
    put_le32(si + 0, seg_count);
    if (in->fixup_count > 0) {
        put_le32(si + 4u + data_seg_idx * 4u, starts_img_size);
        uint8_t *seg = si + starts_img_size;
        put_le32(seg + 0, seg_info_size);
        put_le16(seg + 4, (uint16_t)page_size);
        put_le16(seg + 6, 6u);
        put_le64(seg + 8, in->data_rva);
        put_le32(seg + 16, 0u);
        put_le16(seg + 20, (uint16_t)page_count);
        for (size_t p = 0; p < page_count; p++) {
            put_le16(seg + 22u + p * 2u, page_starts[p]);
        }
    }
    uint32_t str_cursor = 1u;
    for (size_t i = 0; i < in->import_count; i++) {
        uint32_t ordinal = in->import_ordinals != NULL ? (uint32_t)in->import_ordinals[i] : 1u;
        uint32_t entry = (ordinal & 0xffu) | ((str_cursor & 0x7fffffu) << 9);
        put_le32(buf + imports_off + i * 4u, entry);
        size_t n = strlen(in->imports[i]) + 1u;
        memcpy(buf + symbols_off + str_cursor, in->imports[i], n);
        str_cursor += (uint32_t)n;
    }
    return (TextBuffer){.data = (char *)buf, .length = total, .capacity = total};
}
