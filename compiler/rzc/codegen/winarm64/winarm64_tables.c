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

static void put_u32(char *p, uint32_t v) {
    p[0] = (char)v;
    p[1] = (char)(v >> 8);
    p[2] = (char)(v >> 16);
    p[3] = (char)(v >> 24);
}

static void put_u64(char *p, uint64_t v) {
    put_u32(p, (uint32_t)v);
    put_u32(p + 4, (uint32_t)(v >> 32));
}

static uint32_t align_up32(uint32_t v, uint32_t a) {
    return (v + a - 1u) & ~(a - 1u);
}

const char *winarm64_normalize_dll(const char *dll) {
    size_t len = strlen(dll);
    bool has_ext = len >= 4 && (dll[len - 4] == '.') &&
                   (dll[len - 3] == 'd' || dll[len - 3] == 'D') &&
                   (dll[len - 2] == 'l' || dll[len - 2] == 'L') &&
                   (dll[len - 1] == 'l' || dll[len - 1] == 'L');
    size_t out_len = len + (has_ext ? 0u : 4u);
    char *out = arena_alloc(out_len + 1u);
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)dll[i];
        out[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32u) : (char)c;
    }
    if (!has_ext) {
        memcpy(out + len, ".dll", 4u);
    }
    out[out_len] = '\0';
    return out;
}

typedef struct {
    const char *dll;
    size_t count;
    size_t filled;
    uint32_t ilt_off;
    uint32_t iat_off;
} DllGroup;

void winarm64_build_idata(TextBuffer *sec, uint32_t sec_rva, const WinArm64Import *imports,
                          size_t import_count, uint64_t *iat_slot_rvas, uint32_t *idt_size,
                          uint32_t *iat_rva, uint32_t *iat_size) {
    DllGroup *groups = import_count > 0 ? arena_alloc(import_count * sizeof *groups) : NULL;
    size_t group_count = 0;
    size_t *imp_group = import_count > 0 ? arena_alloc(import_count * sizeof *imp_group) : NULL;
    for (size_t i = 0; i < import_count; i++) {
        size_t found = group_count;
        for (size_t g = 0; g < group_count; g++) {
            if (strcmp(groups[g].dll, imports[i].dll) == 0) {
                found = g;
                break;
            }
        }
        if (found == group_count) {
            groups[group_count] = (DllGroup){.dll = imports[i].dll, .count = 0, .filled = 0};
            group_count++;
        }
        groups[found].count++;
        imp_group[i] = found;
    }
    *idt_size = (uint32_t)((group_count + 1u) * 20u);
    uint32_t ilt_start = align_up32(*idt_size, 8u);
    uint32_t cursor = ilt_start;
    for (size_t g = 0; g < group_count; g++) {
        groups[g].ilt_off = cursor;
        cursor += (uint32_t)((groups[g].count + 1u) * 8u);
    }
    uint32_t iat_start = cursor;
    for (size_t g = 0; g < group_count; g++) {
        groups[g].iat_off = cursor;
        cursor += (uint32_t)((groups[g].count + 1u) * 8u);
    }
    uint32_t iat_end = cursor;
    *iat_rva = sec_rva + iat_start;
    *iat_size = iat_end - iat_start;
    for (uint32_t i = 0; i < iat_end; i++) {
        append_u8(sec, 0);
    }
    uint32_t *dll_name_rvas = group_count > 0 ? arena_alloc(group_count * sizeof *dll_name_rvas) : NULL;
    for (size_t g = 0; g < group_count; g++) {
        dll_name_rvas[g] = sec_rva + (uint32_t)sec->length;
        text_append_bytes(sec, groups[g].dll, strlen(groups[g].dll) + 1u);
        if ((sec->length & 1u) != 0) {
            append_u8(sec, 0);
        }
    }
    for (size_t i = 0; i < import_count; i++) {
        size_t g = imp_group[i];
        size_t slot = groups[g].filled++;
        uint64_t hint_rva = sec_rva + (uint64_t)sec->length;
        append_u16(sec, 0);
        text_append_bytes(sec, imports[i].symbol, strlen(imports[i].symbol) + 1u);
        if ((sec->length & 1u) != 0) {
            append_u8(sec, 0);
        }
        uint32_t ilt_pos = groups[g].ilt_off + (uint32_t)(slot * 8u);
        uint32_t iat_pos = groups[g].iat_off + (uint32_t)(slot * 8u);
        put_u64(sec->data + ilt_pos, hint_rva);
        put_u64(sec->data + iat_pos, hint_rva);
        iat_slot_rvas[i] = sec_rva + (uint64_t)iat_pos;
    }
    for (size_t g = 0; g < group_count; g++) {
        char *desc = sec->data + g * 20u;
        put_u32(desc + 0, sec_rva + groups[g].ilt_off);
        put_u32(desc + 12, dll_name_rvas[g]);
        put_u32(desc + 16, sec_rva + groups[g].iat_off);
    }
}
#endif
