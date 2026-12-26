#include "codegen/elf64/elf64_arch.h"
#include "codegen/elf64/elf64_lib_internal.h"

#include <stdlib.h>
#include <string.h>

void elf64_shared_layout(size_t text_len, const char *soname,
                         const Elf64Export *exports, int export_count,
                         uint64_t *code_vaddr_out, uint64_t *data_off_out, uint64_t *data_vaddr_out) {
    uint64_t code_vaddr = 0x120ULL;
    uint64_t dynsym_off = (code_vaddr + (uint64_t)text_len + 7ULL) & ~7ULL;
    uint64_t dynsym_len = (uint64_t)(export_count + 1) * 24ULL;
    const char *so = (soname != NULL && soname[0] != '\0') ? soname : "librazum.so";
    uint64_t dynstr_len = 1ULL + (uint64_t)strlen(so) + 1ULL;
    for (int i = 0; i < export_count; i++) {
        dynstr_len += (uint64_t)strlen(exports[i].name) + 1ULL;
    }
    uint64_t hash_off = (dynsym_off + dynsym_len + dynstr_len + 3ULL) & ~3ULL;
    uint32_t nbucket = export_count > 0 ? (uint32_t)export_count : 1u;
    uint32_t nchain = (uint32_t)export_count + 1u;
    uint64_t hash_len = (2ULL + (uint64_t)nbucket + (uint64_t)nchain) * 4ULL;
    uint64_t rx_end = hash_off + hash_len;
    uint64_t rw_off = (rx_end + 15ULL) & ~15ULL;
    uint64_t rw_vaddr = rw_off + 0x10000ULL;
    *code_vaddr_out = code_vaddr;
    *data_off_out = rw_off;
    *data_vaddr_out = rw_vaddr;
}

TextBuffer emit_elf64_shared(uint16_t machine, uint32_t e_flags, bool big_endian,
                             const char *soname,
                             const char *text, size_t text_len,
                             const char *data, size_t data_len,
                             uint64_t code_vaddr, uint64_t data_off, uint64_t data_vaddr,
                             const Elf64Export *exports, int export_count) {
    TextBuffer dynstr = {0};
    elf64_b1(&dynstr, 0);
    uint32_t soname_off = (uint32_t)dynstr.length;
    const char *so = (soname != NULL && soname[0] != '\0') ? soname : "librazum.so";
    text_append_bytes(&dynstr, so, strlen(so) + 1);
    uint32_t *name_offs = export_count > 0 ? malloc((size_t)export_count * sizeof *name_offs) : NULL;
    for (int i = 0; i < export_count; i++) {
        name_offs[i] = (uint32_t)dynstr.length;
        text_append_bytes(&dynstr, exports[i].name, strlen(exports[i].name) + 1);
    }

    TextBuffer dynsym = {0};
    elf64_emit_sym(&dynsym, big_endian, 0, 0, 0, 0, 0, 0);
    for (int i = 0; i < export_count; i++) {
        uint8_t info = exports[i].is_function ? 0x12u : 0x11u;
        uint16_t shndx = exports[i].is_function ? 1u : 2u;
        uint64_t val = (exports[i].is_function ? code_vaddr : data_vaddr) + exports[i].value;
        elf64_emit_sym(&dynsym, big_endian, name_offs[i], info, 0, shndx, val, exports[i].size);
    }

    uint32_t nbucket = export_count > 0 ? (uint32_t)export_count : 1u;
    uint32_t nchain = (uint32_t)export_count + 1u;
    uint32_t *buckets = calloc(nbucket, sizeof *buckets);
    uint32_t *chains = calloc(nchain, sizeof *chains);
    for (int i = 0; i < export_count; i++) {
        uint32_t sym_idx = (uint32_t)(i + 1);
        uint32_t b = elf64_sysv_hash(exports[i].name) % nbucket;
        chains[sym_idx] = buckets[b];
        buckets[b] = sym_idx;
    }
    TextBuffer hash_buf = {0};
    elf64_u32(&hash_buf, big_endian, nbucket);
    elf64_u32(&hash_buf, big_endian, nchain);
    for (uint32_t i = 0; i < nbucket; i++) { elf64_u32(&hash_buf, big_endian, buckets[i]); }
    for (uint32_t i = 0; i < nchain; i++) { elf64_u32(&hash_buf, big_endian, chains[i]); }
    free(buckets);
    free(chains);

    uint64_t text_off = code_vaddr;
    uint64_t dynsym_off = (text_off + text_len + 7ULL) & ~7ULL;
    uint64_t dynstr_off = dynsym_off + dynsym.length;
    uint64_t hash_off = (dynstr_off + dynstr.length + 3ULL) & ~3ULL;
    uint64_t rx_end = hash_off + hash_buf.length;

    uint64_t rw_off = data_off;
    uint64_t rw_vaddr = data_vaddr;
    if (rw_off < rx_end) {
        rw_off = (rx_end + 15ULL) & ~15ULL;
        rw_vaddr = rw_off + 0x10000ULL;
    }
    uint64_t dyn_off = (rw_off + data_len + 7ULL) & ~7ULL;
    uint64_t dyn_vaddr = rw_vaddr + (dyn_off - rw_off);
    uint64_t dyn_size = 8ULL * 16ULL;
    uint64_t rw_end = dyn_off + dyn_size;

    static const char shstr[] = "\0.text\0.data\0.dynsym\0.dynstr\0.hash\0.dynamic\0.shstrtab";
    size_t shstr_len = sizeof(shstr);
    uint64_t shstr_off = rw_end;
    uint64_t shdr_off = (shstr_off + shstr_len + 7ULL) & ~7ULL;

    TextBuffer dynamic = {0};
    elf64_u64(&dynamic, big_endian, 14); elf64_u64(&dynamic, big_endian, soname_off);
    elf64_u64(&dynamic, big_endian, 4);  elf64_u64(&dynamic, big_endian, hash_off);
    elf64_u64(&dynamic, big_endian, 5);  elf64_u64(&dynamic, big_endian, dynstr_off);
    elf64_u64(&dynamic, big_endian, 6);  elf64_u64(&dynamic, big_endian, dynsym_off);
    elf64_u64(&dynamic, big_endian, 10); elf64_u64(&dynamic, big_endian, dynstr.length);
    elf64_u64(&dynamic, big_endian, 11); elf64_u64(&dynamic, big_endian, 24);
    elf64_u64(&dynamic, big_endian, 30); elf64_u64(&dynamic, big_endian, 0);
    elf64_u64(&dynamic, big_endian, 0);  elf64_u64(&dynamic, big_endian, 0);

    TextBuffer elf = {0};
    elf64_b1(&elf, 0x7F); elf64_b1(&elf, 'E'); elf64_b1(&elf, 'L'); elf64_b1(&elf, 'F');
    elf64_b1(&elf, 2); elf64_b1(&elf, big_endian ? 2 : 1); elf64_b1(&elf, 1); elf64_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { elf64_b1(&elf, 0); }
    elf64_u16(&elf, big_endian, 3);
    elf64_u16(&elf, big_endian, machine);
    elf64_u32(&elf, big_endian, 1);
    elf64_u64(&elf, big_endian, 0);
    elf64_u64(&elf, big_endian, 64);
    elf64_u64(&elf, big_endian, shdr_off);
    elf64_u32(&elf, big_endian, e_flags);
    elf64_u16(&elf, big_endian, 64);
    elf64_u16(&elf, big_endian, 56);
    elf64_u16(&elf, big_endian, 4);
    elf64_u16(&elf, big_endian, 64);
    elf64_u16(&elf, big_endian, 8);
    elf64_u16(&elf, big_endian, 7);

    elf64_emit_phdr(&elf, big_endian, 1, 5, 0, 0, rx_end, rx_end, 0x10000ULL);
    elf64_emit_phdr(&elf, big_endian, 1, 6, rw_off, rw_vaddr, rw_end - rw_off, rw_end - rw_off, 0x10000ULL);
    elf64_emit_phdr(&elf, big_endian, 2, 6, dyn_off, dyn_vaddr, dyn_size, dyn_size, 8);
    elf64_emit_phdr(&elf, big_endian, 0x6474E551u, 6, 0, 0, 0, 0, 16);

    while (elf.length < text_off) { elf64_b1(&elf, 0); }
    if (text_len > 0) { text_append_bytes(&elf, text, text_len); }
    while (elf.length < dynsym_off) { elf64_b1(&elf, 0); }
    text_append_bytes(&elf, dynsym.data, dynsym.length);
    text_append_bytes(&elf, dynstr.data, dynstr.length);
    while (elf.length < hash_off) { elf64_b1(&elf, 0); }
    text_append_bytes(&elf, hash_buf.data, hash_buf.length);
    while (elf.length < rw_off) { elf64_b1(&elf, 0); }
    if (data_len > 0) { text_append_bytes(&elf, data, data_len); }
    while (elf.length < dyn_off) { elf64_b1(&elf, 0); }
    text_append_bytes(&elf, dynamic.data, dynamic.length);
    text_append_bytes(&elf, shstr, shstr_len);
    elf64_pad(&elf, 8);

    elf64_emit_shdr(&elf, big_endian, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    elf64_emit_shdr(&elf, big_endian, 1, 1, 6, text_off, text_off, text_len, 0, 0, 16, 0);
    elf64_emit_shdr(&elf, big_endian, 7, 1, 3, rw_vaddr, rw_off, data_len, 0, 0, 8, 0);
    elf64_emit_shdr(&elf, big_endian, 13, 11, 2, dynsym_off, dynsym_off, dynsym.length, 4, 1, 8, 24);
    elf64_emit_shdr(&elf, big_endian, 21, 3, 2, dynstr_off, dynstr_off, dynstr.length, 0, 0, 1, 0);
    elf64_emit_shdr(&elf, big_endian, 29, 5, 2, hash_off, hash_off, hash_buf.length, 3, 0, 4, 4);
    elf64_emit_shdr(&elf, big_endian, 35, 6, 3, dyn_vaddr, dyn_off, dyn_size, 4, 0, 8, 16);
    elf64_emit_shdr(&elf, big_endian, 44, 3, 0, 0, shstr_off, shstr_len, 0, 0, 1, 0);

    free(name_offs);
    free(dynstr.data);
    free(dynsym.data);
    free(hash_buf.data);
    free(dynamic.data);
    return elf;
}
