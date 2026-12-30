#include "codegen/bsd/bsd.h"

uint8_t *bsd_put_phdr(uint8_t *p, uint32_t type, uint32_t flags, uint64_t off, uint64_t vaddr,
                      uint64_t filesz, uint64_t memsz, uint64_t align) {
    bsd_w32(p + 0, type);
    bsd_w32(p + 4, flags);
    bsd_w64(p + 8, off);
    bsd_w64(p + 16, vaddr);
    bsd_w64(p + 24, vaddr);
    bsd_w64(p + 32, filesz);
    bsd_w64(p + 40, memsz);
    bsd_w64(p + 48, align);
    return p + 56;
}

uint8_t *bsd_put_dyn(uint8_t *p, uint64_t tag, uint64_t val) {
    bsd_w64(p + 0, tag);
    bsd_w64(p + 8, val);
    return p + 16;
}

void bsd_emit_sym(uint8_t *p, uint32_t name, uint8_t info, uint16_t shndx, uint64_t value) {
    bsd_w32(p + 0, name);
    p[4] = info;
    p[5] = 0u;
    bsd_w16(p + 6, shndx);
    bsd_w64(p + 8, value);
    bsd_w64(p + 16, 0u);
}

void bsd_arch_info(TargetCPU cpu, uint16_t *machine, uint64_t *page, uint32_t *glob_dat, uint32_t *relative) {
    if (cpu == TARGET_CPU_ARM64) {
        *machine = 183u;
        *page = 0x10000u;
        *glob_dat = 1025u;
        *relative = 1027u;
    } else if (cpu == TARGET_CPU_RISCV64) {
        *machine = 243u;
        *page = 0x1000u;
        *glob_dat = 2u;
        *relative = 3u;
    } else {
        *machine = 62u;
        *page = 0x1000u;
        *glob_dat = 6u;
        *relative = 8u;
    }
}

void bsd_emit_hash_table(uint8_t *hash_ptr, const char *const *sym_names, size_t sym_count) {
    uint32_t nbucket = (uint32_t)sym_count;
    bsd_w32(hash_ptr + 0, nbucket);
    bsd_w32(hash_ptr + 4, nbucket);
    uint8_t *buckets = hash_ptr + 8u;
    uint8_t *chains = buckets + (size_t)nbucket * 4u;
    for (size_t i = 1; i < sym_count; i++) {
        uint32_t b = bsd_elf_hash(sym_names[i]) % nbucket;
        uint32_t prev = bsd_rd32(buckets + b * 4u);
        bsd_w32(chains + i * 4u, prev);
        bsd_w32(buckets + b * 4u, (uint32_t)i);
    }
}
