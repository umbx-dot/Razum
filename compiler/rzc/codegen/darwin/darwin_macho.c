#include "codegen/darwin/darwin.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"

static void w32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v); p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void w64(uint8_t *p, uint64_t v) {
    w32(p, (uint32_t)(v)); w32(p + 4, (uint32_t)(v >> 32));
}

static uint64_t align_up(uint64_t v, uint64_t a) {
    return (v + a - 1u) & ~(a - 1u);
}

static uint8_t *emit_seg(uint8_t *p, const char *name, uint64_t vmaddr, uint64_t vmsize,
                         uint64_t fileoff, uint64_t filesize, uint32_t maxp, uint32_t initp, uint32_t nsects) {
    w32(p + 0, 0x19u); w32(p + 4, 72u + nsects * 80u);
    strncpy((char *)(p + 8), name, 16);
    w64(p + 24, vmaddr); w64(p + 32, vmsize); w64(p + 40, fileoff); w64(p + 48, filesize);
    w32(p + 56, maxp); w32(p + 60, initp); w32(p + 64, nsects); w32(p + 68, 0u);
    return p + 72;
}

static uint8_t *emit_sec(uint8_t *p, const char *sect, const char *seg, uint64_t addr,
                         uint64_t size, uint32_t off, uint32_t align, uint32_t flags) {
    strncpy((char *)(p + 0), sect, 16); strncpy((char *)(p + 16), seg, 16);
    w64(p + 32, addr); w64(p + 40, size);
    w32(p + 48, off); w32(p + 52, align); w32(p + 64, flags);
    return p + 80;
}

static uint8_t *emit_linkdata(uint8_t *p, uint32_t cmd, uint32_t off, uint32_t size) {
    w32(p + 0, cmd); w32(p + 4, 16u); w32(p + 8, off); w32(p + 12, size);
    return p + 16;
}

static uint8_t *emit_dylib_cmd(uint8_t *p, uint32_t cmd, const char *path, uint32_t cur_ver, uint32_t compat_ver) {
    size_t len = strlen(path) + 1u;
    uint32_t cmdsize = (uint32_t)align_up(24u + len, 8u);
    w32(p + 0, cmd); w32(p + 4, cmdsize); w32(p + 8, 24u); w32(p + 12, 2u);
    w32(p + 16, cur_ver); w32(p + 20, compat_ver);
    memcpy(p + 24, path, len);
    return p + cmdsize;
}

TextBuffer darwin_build_macho(const MachOInput *in) {
    bool is_dylib = in->dylib_name != NULL;
    uint64_t base = is_dylib ? 0u : UINT64_C(0x100000000);
    uint64_t page = in->arm64 ? 0x4000u : 0x1000u;
    const char *ident = is_dylib ? in->dylib_name : "a.out";
    uint8_t *data_copy = arena_alloc(in->data_seg_size > 0 ? in->data_seg_size : 1u);
    if (in->data_seg_size > 0) {
        memcpy(data_copy, in->data_bytes, in->data_seg_size);
    }
    TextBuffer fixups = darwin_build_fixups(in, data_copy);
    TextBuffer exports_trie = darwin_build_exports_trie(in->exports, in->export_count);
    TextBuffer syms = {0};
    TextBuffer strs = {0};
    darwin_build_symtab(in->exports, in->export_count, base, &syms, &strs);
    uint64_t linkedit_off = in->text_seg_size + in->data_seg_size;
    uint32_t fixups_off = (uint32_t)linkedit_off;
    uint32_t exports_off = fixups_off + (uint32_t)fixups.length;
    uint32_t sym_off = exports_off + (uint32_t)exports_trie.length;
    uint32_t str_off = sym_off + (uint32_t)syms.length;
    uint32_t codesig_off = (uint32_t)align_up(str_off + strs.length, 16u);
    size_t codesig_size = darwin_codesign_size(codesig_off, ident);
    size_t total = codesig_off + codesig_size;
    uint64_t linkedit_filesize = total - linkedit_off;
    uint64_t linkedit_vmsize = align_up(linkedit_filesize, page);
    uint8_t *out = arena_alloc(total);
    memset(out, 0, total);
    uint32_t text_nsects = in->rodata_size > 0 ? 2u : 1u;
    uint32_t data_nsects = (in->data_sec_size > 0 ? 1u : 0u) + (in->got_size > 0 ? 1u : 0u);
    uint8_t *p = out + 32;
    if (!is_dylib) {
        p = emit_seg(p, "__PAGEZERO", 0, base, 0, 0, 0, 0, 0);
    }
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
    if (is_dylib) {
        size_t id_len = strlen(in->dylib_name) + 16u;
        char *id_path = arena_alloc(id_len);
        if (in->dylib_name[0] == '@' || in->dylib_name[0] == '/') {
            snprintf(id_path, id_len, "%s", in->dylib_name);
        } else {
            snprintf(id_path, id_len, "@rpath/%s", in->dylib_name);
        }
        p = emit_dylib_cmd(p, 0x0du, id_path, 0x00010000u, 0x00010000u);
    }
    p = emit_linkdata(p, 0x80000034u, fixups_off, (uint32_t)fixups.length);
    p = emit_linkdata(p, 0x80000033u, exports_off, (uint32_t)exports_trie.length);
    w32(p + 0, 0x02u);
    w32(p + 4, 24u);
    w32(p + 8, sym_off);
    w32(p + 12, (uint32_t)in->export_count);
    w32(p + 16, str_off);
    w32(p + 20, (uint32_t)strs.length);
    p += 24;
    w32(p + 0, 0x0bu);
    w32(p + 4, 80u);
    w32(p + 20, (uint32_t)in->export_count);
    w32(p + 24, (uint32_t)in->export_count);
    p += 80;
    if (!is_dylib) {
        w32(p + 0, 0x0eu);
        w32(p + 4, 32u);
        w32(p + 8, 12u);
        memcpy(p + 12, "/usr/lib/dyld", 14);
        p += 32;
    }
    uint8_t digest[32];
    darwin_sha256(in->text_bytes, in->text_size, digest);
    digest[6] = (uint8_t)((digest[6] & 0x0fu) | 0x40u);
    digest[8] = (uint8_t)((digest[8] & 0x3fu) | 0x80u);
    w32(p + 0, 0x1bu);
    w32(p + 4, 24u);
    memcpy(p + 8, digest, 16);
    p += 24;
    uint32_t platform = 1u;
    uint32_t minos = 0x000c0000u;
    uint32_t sdk = 0x000e0000u;
    if (in->target == TARGET_IOS) { platform = 2u; minos = 0x000f0000u; sdk = 0x00120000u; }
    else if (in->target == TARGET_IOS_SIM) { platform = 7u; minos = 0x000f0000u; sdk = 0x00120000u; }
    else if (in->target == TARGET_TVOS) { platform = 3u; minos = 0x000f0000u; sdk = 0x00120000u; }
    else if (in->target == TARGET_TVOS_SIM) { platform = 8u; minos = 0x000f0000u; sdk = 0x00120000u; }
    else if (in->target == TARGET_WATCHOS) { platform = 4u; minos = 0x00080000u; sdk = 0x000b0000u; }
    else if (in->target == TARGET_WATCHOS_SIM) { platform = 9u; minos = 0x00080000u; sdk = 0x000b0000u; }
    else if (in->target == TARGET_VISIONOS) { platform = 11u; minos = 0x00010000u; sdk = 0x00020000u; }
    else if (in->target == TARGET_VISIONOS_SIM) { platform = 12u; minos = 0x00010000u; sdk = 0x00020000u; }
    w32(p + 0, 0x32u);
    w32(p + 4, 24u);
    w32(p + 8, platform);
    w32(p + 12, minos);
    w32(p + 16, sdk);
    w32(p + 20, 0u);
    p += 24;
    w32(p + 0, 0x2au);
    w32(p + 4, 16u);
    w64(p + 8, 0u);
    p += 16;
    if (!is_dylib) {
        w32(p + 0, 0x80000028u);
        w32(p + 4, 24u);
        w64(p + 8, in->entry_off);
        w64(p + 16, 0u);
        p += 24;
    }
    p = emit_dylib_cmd(p, 0x0cu, "/usr/lib/libSystem.B.dylib", 0x05270000u, 0x00010000u);
    for (size_t i = 0; i < in->extra_dylib_count; i++) {
        p = emit_dylib_cmd(p, 0x0cu, in->extra_dylibs[i], 0x00010000u, 0x00010000u);
    }
    p = emit_linkdata(p, 0x1du, codesig_off, (uint32_t)codesig_size);
    uint32_t sizeofcmds = (uint32_t)(p - (out + 32));
    w32(out + 0, 0xfeedfacfu);
    w32(out + 4, in->arm64 ? 0x0100000cu : 0x01000007u);
    w32(out + 8, in->arm64 ? 0u : 3u);
    w32(out + 12, is_dylib ? 6u : 2u);
    w32(out + 16, (is_dylib ? 13u : 15u) + (uint32_t)in->extra_dylib_count);
    w32(out + 20, sizeofcmds);
    w32(out + 24, is_dylib ? 0x00100085u : 0x00200085u);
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
    memcpy(out + exports_off, exports_trie.data, exports_trie.length);
    if (syms.length > 0) {
        memcpy(out + sym_off, syms.data, syms.length);
    }
    memcpy(out + str_off, strs.data, strs.length);
    TextBuffer sig = darwin_build_codesign(out, codesig_off, in->text_seg_size, ident, is_dylib);
    memcpy(out + codesig_off, sig.data, sig.length);
    return (TextBuffer){.data = (char *)out, .length = total, .capacity = total};
}
