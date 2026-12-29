#include "codegen/darwin/darwin.h"

#include <string.h>

#include "common/arena.h"

static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v);
}

static void put_be64(uint8_t *p, uint64_t v) {
    put_be32(p, (uint32_t)(v >> 32));
    put_be32(p + 4, (uint32_t)(v));
}

size_t darwin_codesign_size(size_t code_limit, const char *ident) {
    size_t slots = (code_limit + 4095u) / 4096u;
    size_t ident_len = strlen(ident) + 1u;
    size_t cd_len = 88u + ident_len + slots * 32u;
    return 20u + cd_len;
}

TextBuffer darwin_build_codesign(const uint8_t *image, size_t code_limit, uint64_t text_size,
                                 const char *ident, bool is_dylib) {
    size_t slots = (code_limit + 4095u) / 4096u;
    size_t ident_len = strlen(ident) + 1u;
    size_t cd_len = 88u + ident_len + slots * 32u;
    size_t total = 20u + cd_len;
    uint8_t *buf = arena_alloc(total);
    memset(buf, 0, total);
    put_be32(buf + 0, 0xfade0cc0u);
    put_be32(buf + 4, (uint32_t)total);
    put_be32(buf + 8, 1u);
    put_be32(buf + 12, 0u);
    put_be32(buf + 16, 20u);
    uint8_t *cd = buf + 20u;
    put_be32(cd + 0, 0xfade0c02u);
    put_be32(cd + 4, (uint32_t)cd_len);
    put_be32(cd + 8, 0x00020400u);
    put_be32(cd + 12, 0x00020002u);
    put_be32(cd + 16, (uint32_t)(88u + ident_len));
    put_be32(cd + 20, 88u);
    put_be32(cd + 24, 0u);
    put_be32(cd + 28, (uint32_t)slots);
    put_be32(cd + 32, (uint32_t)code_limit);
    cd[36] = 32u;
    cd[37] = 2u;
    cd[38] = 0u;
    cd[39] = 12u;
    put_be32(cd + 40, 0u);
    put_be32(cd + 44, 0u);
    put_be32(cd + 48, 0u);
    put_be32(cd + 52, 0u);
    put_be64(cd + 56, 0u);
    put_be64(cd + 64, 0u);
    put_be64(cd + 72, text_size);
    put_be64(cd + 80, is_dylib ? 0u : 1u);
    memcpy(cd + 88u, ident, ident_len);
    uint8_t *hashes = cd + 88u + ident_len;
    for (size_t i = 0; i < slots; i++) {
        size_t off = i * 4096u;
        size_t chunk = code_limit - off;
        if (chunk > 4096u) {
            chunk = 4096u;
        }
        darwin_sha256(image + off, chunk, hashes + i * 32u);
    }
    return (TextBuffer){.data = (char *)buf, .length = total, .capacity = total};
}
