#include "codegen/android/android.h"

#include <string.h>

#include "common/arena.h"

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void w16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static uint32_t align_up(uint32_t v, uint32_t a) { return (v + a - 1u) & ~(a - 1u); }

static void put_phdr32(uint8_t *p, uint32_t type, uint32_t off, uint32_t vaddr,
                       uint32_t filesz, uint32_t memsz, uint32_t flags, uint32_t align) {
    w32(p + 0, type); w32(p + 4, off); w32(p + 8, vaddr); w32(p + 12, vaddr);
    w32(p + 16, filesz); w32(p + 20, memsz); w32(p + 24, flags); w32(p + 28, align);
}

static uint8_t *put_dyn32(uint8_t *p, uint32_t tag, uint32_t val) {
    w32(p + 0, tag); w32(p + 4, val);
    return p + 8;
}

typedef struct {
    uint32_t off, vaddr, filesz, memsz, flags;
} Load32;

TextBuffer android_elf32_to_pie(const uint8_t *elf, size_t len, uint32_t entry_rva,
                                const char *interp, const char *needed) {
    if (elf == NULL || len < 52u || memcmp(elf, "\x7f""ELF\x01\x01\x01", 7) != 0) {
        return (TextBuffer){0};
    }
    uint16_t machine = rd16(elf + 18u);
    uint32_t e_flags = rd32(elf + 36u);
    uint32_t phoff = rd32(elf + 28u);
    uint16_t phnum = rd16(elf + 44u);
    const uint32_t page = 0x1000u;
    const uint32_t shift = 0x1000u;
    Load32 loads[4];
    int lcnt = 0;
    uint32_t orig_rel_va = 0, orig_rel_sz = 0;
    for (uint16_t i = 0; i < phnum; i++) {
        const uint8_t *ph = elf + phoff + (size_t)i * 32u;
        uint32_t ptype = rd32(ph);
        if (ptype == 1u && lcnt < 4) {
            loads[lcnt++] = (Load32){rd32(ph + 4), rd32(ph + 8), rd32(ph + 16), rd32(ph + 20), rd32(ph + 24)};
        } else if (ptype == 2u) {
            uint32_t doff = rd32(ph + 4), dsz = rd32(ph + 16);
            for (uint32_t k = 0; k + 8u <= dsz; k += 8u) {
                uint32_t tag = rd32(elf + doff + k), val = rd32(elf + doff + k + 4);
                if (tag == 17u) { orig_rel_va = val; }
                else if (tag == 18u) { orig_rel_sz = val; }
            }
        }
    }
    if (lcnt == 0) {
        return (TextBuffer){0};
    }
    uint32_t rel_count = orig_rel_sz / 8u;
    uint32_t max_file = 0, max_va = 0;
    for (int i = 0; i < lcnt; i++) {
        if (shift + loads[i].off + loads[i].filesz > max_file) { max_file = shift + loads[i].off + loads[i].filesz; }
        if (shift + loads[i].vaddr + loads[i].memsz > max_va) { max_va = shift + loads[i].vaddr + loads[i].memsz; }
    }
    size_t interp_len = strlen(interp) + 1u;
    size_t needed_len = strlen(needed) + 1u;
    uint32_t str_sz = align_up((uint32_t)(1u + needed_len), 4u);
    uint32_t dyn_file = align_up(max_file, page);
    uint32_t dyn_va = align_up(max_va, page);
    uint32_t hash_rel = 0, str_rel = 16u, sym_rel = 16u + str_sz;
    uint32_t rel_rel = sym_rel + 16u;
    uint32_t dynamic_rel = rel_rel + rel_count * 8u;
    uint32_t dynamic_sz = (rel_count > 0 ? 13u : 9u) * 8u;
    uint32_t dyn_total = dynamic_rel + dynamic_sz;
    size_t total = (size_t)(dyn_file + dyn_total);
    uint8_t *out = arena_alloc(total);
    memset(out, 0, total);
    for (int i = 0; i < lcnt; i++) {
        if (loads[i].filesz > 0 && loads[i].off + loads[i].filesz <= len) {
            memcpy(out + shift + loads[i].off, elf + loads[i].off, loads[i].filesz);
        }
    }
    if (rel_count > 0 && orig_rel_va > 0) {
        uint32_t orig_rel_off = 0;
        for (int i = 0; i < lcnt; i++) {
            if (orig_rel_va >= loads[i].vaddr && orig_rel_va + orig_rel_sz <= loads[i].vaddr + loads[i].filesz) {
                orig_rel_off = loads[i].off + (orig_rel_va - loads[i].vaddr);
                break;
            }
        }
        uint8_t *rp = out + dyn_file + rel_rel;
        for (uint32_t i = 0; i < rel_count; i++) {
            uint32_t r_off = rd32(elf + orig_rel_off + i * 8u);
            uint32_t r_info = rd32(elf + orig_rel_off + i * 8u + 4u);
            w32(rp + i * 8u + 0, shift + r_off);
            w32(rp + i * 8u + 4, r_info);
            for (int s = 0; s < lcnt; s++) {
                if (r_off >= loads[s].vaddr && r_off + 4u <= loads[s].vaddr + loads[s].filesz) {
                    uint32_t fpos = shift + loads[s].off + (r_off - loads[s].vaddr);
                    w32(out + fpos, rd32(out + fpos) + shift);
                    break;
                }
            }
        }
    }
    w32(out + dyn_file + hash_rel + 0, 1u);
    w32(out + dyn_file + hash_rel + 4, 1u);
    memcpy(out + dyn_file + str_rel + 1u, needed, needed_len);
    uint8_t *d = out + dyn_file + dynamic_rel;
    d = put_dyn32(d, 1u, 1u);
    d = put_dyn32(d, 4u, dyn_va + hash_rel);
    d = put_dyn32(d, 5u, dyn_va + str_rel);
    d = put_dyn32(d, 6u, dyn_va + sym_rel);
    d = put_dyn32(d, 10u, str_sz);
    d = put_dyn32(d, 11u, 16u);
    if (rel_count > 0) {
        d = put_dyn32(d, 17u, dyn_va + rel_rel);
        d = put_dyn32(d, 18u, rel_count * 8u);
        d = put_dyn32(d, 19u, 8u);
        d = put_dyn32(d, 0x6ffffffau, rel_count);
    }
    d = put_dyn32(d, 30u, 8u);
    d = put_dyn32(d, 0x6ffffffbu, 0x08000001u);
    put_dyn32(d, 0u, 0u);
    uint16_t out_phnum = (uint16_t)(5 + lcnt);
    uint32_t interp_off = 52u + (uint32_t)out_phnum * 32u;
    memcpy(out + interp_off, interp, interp_len);
    memcpy(out, "\x7f""ELF\x01\x01\x01\x00", 8);
    w16(out + 16u, 3u);
    w16(out + 18u, machine);
    w32(out + 20u, 1u);
    w32(out + 24u, shift + entry_rva);
    w32(out + 28u, 52u);
    w32(out + 36u, e_flags);
    w16(out + 40u, 52u);
    w16(out + 42u, 32u);
    w16(out + 44u, out_phnum);
    w16(out + 46u, 40u);
    uint8_t *ph = out + 52u;
    put_phdr32(ph, 6u, 52u, 52u, (uint32_t)out_phnum * 32u, (uint32_t)out_phnum * 32u, 4u, 4u); ph += 32;
    put_phdr32(ph, 3u, interp_off, interp_off, (uint32_t)interp_len, (uint32_t)interp_len, 4u, 1u); ph += 32;
    put_phdr32(ph, 1u, 0u, 0u, shift + loads[0].filesz, shift + loads[0].memsz, loads[0].flags, page); ph += 32;
    for (int i = 1; i < lcnt; i++) {
        put_phdr32(ph, 1u, shift + loads[i].off, shift + loads[i].vaddr, loads[i].filesz, loads[i].memsz, loads[i].flags, page);
        ph += 32;
    }
    put_phdr32(ph, 1u, dyn_file, dyn_va, dyn_total, dyn_total, 6u, page); ph += 32;
    put_phdr32(ph, 2u, dyn_file + dynamic_rel, dyn_va + dynamic_rel, dynamic_sz, dynamic_sz, 6u, 4u); ph += 32;
    put_phdr32(ph, 0x6474e551u, 0u, 0u, 0u, 0u, 6u, 16u);
    return (TextBuffer){.data = (char *)out, .length = total, .capacity = total};
}
