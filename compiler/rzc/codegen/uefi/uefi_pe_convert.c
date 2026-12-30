#include "codegen/uefi/uefi.h"

#include <string.h>

#include "common/arena.h"

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd64(const uint8_t *p) {
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

static uint32_t align_up(uint32_t v, uint32_t a) {
    return (v + a - 1u) & ~(a - 1u);
}

TextBuffer uefi_pe64_to_efi(uint16_t machine, const uint8_t *pe, size_t pe_len,
                            const uint32_t *reloc_data_offsets, size_t reloc_count) {
    if (pe == NULL || pe_len < 0x100u) {
        return (TextBuffer){0};
    }
    uint32_t pe_off = rd32(pe + 0x3cu);
    if (pe_off + 24u > pe_len) {
        return (TextBuffer){0};
    }
    uint16_t nsecs = rd16(pe + pe_off + 6u);
    uint16_t opt_size = rd16(pe + pe_off + 20u);
    uint32_t opt_off = pe_off + 24u;
    uint32_t sec_off = opt_off + opt_size;
    if (sec_off + (uint32_t)nsecs * 40u > pe_len || opt_size < 112u) {
        return (TextBuffer){0};
    }
    uint32_t entry_rva = rd32(pe + opt_off + 16u);
    uint64_t image_base = rd64(pe + opt_off + 24u);
    if (image_base == 0) {
        image_base = UINT64_C(0x140000000);
    }
    const uint8_t *text_bytes = NULL;
    uint32_t text_rva = 0x1000u;
    uint32_t text_size = 0;
    uint32_t rw_start = 0;
    uint32_t rw_end = 0;
    uint32_t data_sec_rva = 0;
    uint32_t init_end = 0;
    for (uint16_t i = 0; i < nsecs; i++) {
        const uint8_t *s = pe + sec_off + (uint32_t)i * 40u;
        uint32_t vsize = rd32(s + 8u);
        uint32_t vaddr = rd32(s + 12u);
        uint32_t rsize = rd32(s + 16u);
        if (memcmp(s, ".text\0\0\0", 8) == 0) {
            text_rva = vaddr;
            text_size = vsize;
            text_bytes = pe + rd32(s + 20u);
        } else if (memcmp(s, ".rdata\0\0", 8) == 0 || memcmp(s, ".data\0\0\0", 8) == 0 ||
                   memcmp(s, ".bss\0\0\0\0", 8) == 0) {
            if (memcmp(s, ".data\0\0\0", 8) == 0) {
                data_sec_rva = vaddr;
            }
            if (rw_start == 0 || vaddr < rw_start) {
                rw_start = vaddr;
            }
            if (vaddr + vsize > rw_end) {
                rw_end = vaddr + vsize;
            }
            if (memcmp(s, ".bss\0\0\0\0", 8) != 0) {
                uint32_t copy_len = rsize < vsize ? rsize : vsize;
                if (vaddr + copy_len > init_end) {
                    init_end = vaddr + copy_len;
                }
            }
        }
    }
    if (text_bytes == NULL) {
        return (TextBuffer){0};
    }
    uint32_t data_memsz = rw_end > rw_start ? rw_end - rw_start : 0u;
    uint32_t data_filesz = init_end > rw_start ? init_end - rw_start : 0u;
    uint8_t *data_buf = data_memsz > 0 ? arena_alloc(data_memsz) : NULL;
    if (data_buf != NULL) {
        memset(data_buf, 0, data_memsz);
        for (uint16_t i = 0; i < nsecs; i++) {
            const uint8_t *s = pe + sec_off + (uint32_t)i * 40u;
            if (memcmp(s, ".rdata\0\0", 8) == 0 || memcmp(s, ".data\0\0\0", 8) == 0) {
                uint32_t vsize = rd32(s + 8u);
                uint32_t vaddr = rd32(s + 12u);
                uint32_t rsize = rd32(s + 16u);
                uint32_t rptr = rd32(s + 20u);
                uint32_t copy_len = rsize < vsize ? rsize : vsize;
                if (copy_len > 0 && rptr + copy_len <= pe_len) {
                    memcpy(data_buf + (vaddr - rw_start), pe + rptr, copy_len);
                }
            }
        }
    }
    uint32_t *reloc_rvas = reloc_count > 0 ? arena_alloc(reloc_count * sizeof *reloc_rvas) : NULL;
    size_t valid_relocs = 0;
    for (size_t i = 0; i < reloc_count; i++) {
        uint32_t rva = data_sec_rva + reloc_data_offsets[i];
        if (data_sec_rva != 0 && rva >= rw_start && rva + 8u <= rw_end) {
            reloc_rvas[valid_relocs++] = rva;
        }
    }
    UefiPeInput in = {
        .machine = machine,
        .image_base = image_base,
        .text_bytes = text_bytes,
        .text_size = text_size,
        .text_rva = text_rva,
        .entry_rva = entry_rva,
        .data_bytes = data_buf,
        .data_filesz = data_filesz,
        .data_memsz = data_memsz,
        .data_rva = rw_start > 0 ? rw_start : align_up(text_rva + text_size, 0x1000u),
        .data_pad = 0,
        .reloc_rvas = reloc_rvas,
        .reloc_count = valid_relocs,
    };
    return uefi_build_pe(&in);
}
