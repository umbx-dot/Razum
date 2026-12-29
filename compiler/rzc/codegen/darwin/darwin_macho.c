#include "codegen/darwin/darwin.h"

#include <string.h>

#include "common/arena.h"

static void w32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void w64(uint8_t *p, uint64_t v) {
    w32(p, (uint32_t)(v));
    w32(p + 4, (uint32_t)(v >> 32));
}

static uint64_t align_up(uint64_t v, uint64_t a) {
    return (v + a - 1u) & ~(a - 1u);
}

static uint8_t *emit_seg(uint8_t *p, const char *name, uint64_t vmaddr, uint64_t vmsize,
                         uint64_t fileoff, uint64_t filesize, uint32_t maxp, uint32_t initp, uint32_t nsects) {
    uint32_t cmdsize = 72u + nsects * 80u;
    w32(p + 0, 0x19u);
    w32(p + 4, cmdsize);
    strncpy((char *)(p + 8), name, 16);
    w64(p + 24, vmaddr);
    w64(p + 32, vmsize);
    w64(p + 40, fileoff);
    w64(p + 48, filesize);
    w32(p + 56, maxp);
    w32(p + 60, initp);
    w32(p + 64, nsects);
    w32(p + 68, 0u);
    return p + 72;
}

static uint8_t *emit_sec(uint8_t *p, const char *sect, const char *seg, uint64_t addr,
                         uint64_t size, uint32_t off, uint32_t align, uint32_t flags) {
    strncpy((char *)(p + 0), sect, 16);
    strncpy((char *)(p + 16), seg, 16);
    w64(p + 32, addr);
    w64(p + 40, size);
    w32(p + 48, off);
    w32(p + 52, align);
    w32(p + 56, 0u);
    w32(p + 60, 0u);
    w32(p + 64, flags);
    w32(p + 68, 0u);
    w32(p + 72, 0u);
    w32(p + 76, 0u);
    return p + 80;
}

static uint8_t *emit_linkdata(uint8_t *p, uint32_t cmd, uint32_t off, uint32_t size) {
    w32(p + 0, cmd);
    w32(p + 4, 16u);
    w32(p + 8, off);
    w32(p + 12, size);
    return p + 16;
}

TextBuffer darwin_build_macho(const MachOInput *in) {
    const uint64_t base = UINT64_C(0x100000000);
    uint64_t page = in->arm64 ? 0x4000u : 0x1000u;
    uint8_t *data_copy = arena_alloc(in->data_seg_size > 0 ? in->data_seg_size : 1u);
    if (in->data_seg_size > 0) {
        memcpy(data_copy, in->data_bytes, in->data_seg_size);
    }
    TextBuffer fixups = darwin_build_fixups(in, data_copy);
    uint64_t linkedit_off = in->text_seg_size + in->data_seg_size;
    uint32_t fixups_off = (uint32_t)linkedit_off;
    uint32_t exports_off = fixups_off + (uint32_t)fixups.length;
    uint32_t exports_size = 8u;
    uint32_t sym_off = exports_off + exports_size;
    uint32_t str_size = 8u;
    uint32_t codesig_off = (uint32_t)align_up(sym_off + str_size, 16u);
    size_t codesig_size = darwin_codesign_size(codesig_off, "a.out");
    size_t total = codesig_off + codesig_size;
    uint64_t linkedit_filesize = total - linkedit_off;
    uint64_t linkedit_vmsize = align_up(linkedit_filesize, page);
    uint8_t *out = arena_alloc(total);
    memset(out, 0, total);
    uint32_t text_nsects = in->rodata_size > 0 ? 2u : 1u;
    uint32_t data_nsects = (in->data_sec_size > 0 ? 1u : 0u) + (in->got_size > 0 ? 1u : 0u);
    uint8_t *p = out + 32;
    p = emit_seg(p, "__PAGEZERO", 0, base, 0, 0, 0, 0, 0);
    p = emit_seg(p, "__TEXT", base, in->text_seg_size, 0, in->text_seg_size, 5, 5, text_nsects);
    p = emit_sec(p, "__text", "__TEXT", base + in->text_rva, in->text_size, (uint32_t)in->text_rva, 4, 0x80000400u);
    if (in->rodata_size > 0) {
        p = emit_sec(p, "__const", "__TEXT", base + in->rodata_rva, in->rodata_size, (uint32_t)in->rodata_rva, 4, 0);
    }
    p = emit_seg(p, "__DATA", base + in->data_rva, in->data_seg_size, in->text_seg_size, in->data_seg_size, 3, 3, data_nsects);
    if (in->data_sec_size > 0) {
        uint32_t off = (uint32_t)(in->text_seg_size + (in->data_sec_rva - in->data_rva));
        p = emit_sec(p, "__data", "__DATA", base + in->data_sec_rva, in->data_sec_size, off, 3, 0);
    }
    if (in->got_size > 0) {
        uint32_t off = (uint32_t)(in->text_seg_size + (in->got_rva - in->data_rva));
        p = emit_sec(p, "__got", "__DATA", base + in->got_rva, in->got_size, off, 3, 0);
    }
    p = emit_seg(p, "__LINKEDIT", base + in->data_rva + in->data_seg_size, linkedit_vmsize, linkedit_off, linkedit_filesize, 1, 1, 0);
    p = emit_linkdata(p, 0x80000034u, fixups_off, (uint32_t)fixups.length);
    p = emit_linkdata(p, 0x80000033u, exports_off, exports_size);
    w32(p + 0, 0x02u);
    w32(p + 4, 24u);
    w32(p + 8, sym_off);
    w32(p + 12, 0u);
    w32(p + 16, sym_off);
    w32(p + 20, str_size);
    p += 24;
    w32(p + 0, 0x0bu);
    w32(p + 4, 80u);
    p += 80;
    w32(p + 0, 0x0eu);
    w32(p + 4, 32u);
    w32(p + 8, 12u);
    memcpy(p + 12, "/usr/lib/dyld", 14);
    p += 32;
    uint8_t digest[32];
    darwin_sha256(in->text_bytes, in->text_size, digest);
    digest[6] = (uint8_t)((digest[6] & 0x0fu) | 0x40u);
    digest[8] = (uint8_t)((digest[8] & 0x3fu) | 0x80u);
    w32(p + 0, 0x1bu);
    w32(p + 4, 24u);
    memcpy(p + 8, digest, 16);
    p += 24;
    w32(p + 0, 0x32u);
    w32(p + 4, 24u);
    w32(p + 8, 1u);
    w32(p + 12, 0x000c0000u);
    w32(p + 16, 0x000e0000u);
    w32(p + 20, 0u);
    p += 24;
    w32(p + 0, 0x2au);
    w32(p + 4, 16u);
    w64(p + 8, 0u);
    p += 16;
    w32(p + 0, 0x80000028u);
    w32(p + 4, 24u);
    w64(p + 8, in->entry_off);
    w64(p + 16, 0u);
    p += 24;
    w32(p + 0, 0x0cu);
    w32(p + 4, 56u);
    w32(p + 8, 24u);
    w32(p + 12, 2u);
    w32(p + 16, 0x05270000u);
    w32(p + 20, 0x00010000u);
    memcpy(p + 24, "/usr/lib/libSystem.B.dylib", 27);
    p += 56;
    p = emit_linkdata(p, 0x1du, codesig_off, (uint32_t)codesig_size);
    uint32_t sizeofcmds = (uint32_t)(p - (out + 32));
    w32(out + 0, 0xfeedfacfu);
    w32(out + 4, in->arm64 ? 0x0100000cu : 0x01000007u);
    w32(out + 8, in->arm64 ? 0u : 3u);
    w32(out + 12, 2u);
    w32(out + 16, 15u);
    w32(out + 20, sizeofcmds);
    w32(out + 24, 0x00200085u);
    w32(out + 28, 0u);
    if (in->text_size > 0) {
        memcpy(out + in->text_rva, in->text_bytes, in->text_size);
    }
    if (in->rodata_size > 0) {
        memcpy(out + in->rodata_rva, in->rodata_bytes, in->rodata_size);
    }
    if (in->data_seg_size > 0) {
        memcpy(out + in->text_seg_size, data_copy, in->data_seg_size);
    }
    memcpy(out + fixups_off, fixups.data, fixups.length);
    TextBuffer sig = darwin_build_codesign(out, codesig_off, in->text_seg_size, "a.out");
    memcpy(out + codesig_off, sig.data, sig.length);
    return (TextBuffer){.data = (char *)out, .length = total, .capacity = total};
}
