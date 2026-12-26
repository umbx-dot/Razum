#include "codegen/elf64/elf64_lib_internal.h"

void elf64_b1(TextBuffer *b, uint8_t v) { text_append_bytes(b, (const char *)&v, 1); }

void elf64_u16(TextBuffer *b, bool be, uint16_t v) {
    uint8_t d[2];
    if (be) {
        d[0] = (uint8_t)(v >> 8);
        d[1] = (uint8_t)v;
    } else {
        d[0] = (uint8_t)v;
        d[1] = (uint8_t)(v >> 8);
    }
    text_append_bytes(b, (const char *)d, 2);
}

void elf64_u32(TextBuffer *b, bool be, uint32_t v) {
    uint8_t d[4];
    if (be) {
        d[0] = (uint8_t)(v >> 24);
        d[1] = (uint8_t)(v >> 16);
        d[2] = (uint8_t)(v >> 8);
        d[3] = (uint8_t)v;
    } else {
        d[0] = (uint8_t)v;
        d[1] = (uint8_t)(v >> 8);
        d[2] = (uint8_t)(v >> 16);
        d[3] = (uint8_t)(v >> 24);
    }
    text_append_bytes(b, (const char *)d, 4);
}

void elf64_u64(TextBuffer *b, bool be, uint64_t v) {
    if (be) {
        elf64_u32(b, true, (uint32_t)(v >> 32));
        elf64_u32(b, true, (uint32_t)v);
    } else {
        elf64_u32(b, false, (uint32_t)v);
        elf64_u32(b, false, (uint32_t)(v >> 32));
    }
}

void elf64_pad(TextBuffer *b, size_t align) {
    while ((b->length & (align - 1)) != 0) {
        elf64_b1(b, 0);
    }
}

uint32_t elf64_sysv_hash(const char *name) {
    uint32_t h = 0;
    for (const unsigned char *p = (const unsigned char *)name; *p != 0; p++) {
        h = (h << 4) + (uint32_t)*p;
        uint32_t g = h & 0xF0000000u;
        if (g != 0) {
            h ^= g >> 24;
        }
        h &= ~g;
    }
    return h;
}

void elf64_emit_shdr(TextBuffer *b, bool be, uint32_t name, uint32_t type, uint64_t flags,
                     uint64_t addr, uint64_t offset, uint64_t size,
                     uint32_t link, uint32_t info, uint64_t align, uint64_t entsize) {
    elf64_u32(b, be, name);
    elf64_u32(b, be, type);
    elf64_u64(b, be, flags);
    elf64_u64(b, be, addr);
    elf64_u64(b, be, offset);
    elf64_u64(b, be, size);
    elf64_u32(b, be, link);
    elf64_u32(b, be, info);
    elf64_u64(b, be, align);
    elf64_u64(b, be, entsize);
}

void elf64_emit_phdr(TextBuffer *b, bool be, uint32_t type, uint32_t flags,
                     uint64_t offset, uint64_t vaddr, uint64_t filesz, uint64_t memsz, uint64_t align) {
    elf64_u32(b, be, type);
    elf64_u32(b, be, flags);
    elf64_u64(b, be, offset);
    elf64_u64(b, be, vaddr);
    elf64_u64(b, be, vaddr);
    elf64_u64(b, be, filesz);
    elf64_u64(b, be, memsz);
    elf64_u64(b, be, align);
}

void elf64_emit_sym(TextBuffer *b, bool be, uint32_t name, uint8_t info, uint8_t other,
                    uint16_t shndx, uint64_t value, uint64_t size) {
    elf64_u32(b, be, name);
    elf64_b1(b, info);
    elf64_b1(b, other);
    elf64_u16(b, be, shndx);
    elf64_u64(b, be, value);
    elf64_u64(b, be, size);
}
