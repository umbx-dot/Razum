#include "codegen/elf64/elf64_arch.h"
#include "codegen/elf64/elf64_lib_internal.h"

#include <stdlib.h>
#include <string.h>

TextBuffer emit_elf64_relocatable(uint16_t machine, uint32_t e_flags, bool big_endian,
                                  const char *text, size_t text_len,
                                  const char *data, size_t data_len,
                                  const Elf64Rela *relas, int rela_count,
                                  const Elf64Export *exports, int export_count) {
    TextBuffer strtab = {0};
    elf64_b1(&strtab, 0);
    uint32_t *name_offs = export_count > 0 ? malloc((size_t)export_count * sizeof *name_offs) : NULL;
    for (int i = 0; i < export_count; i++) {
        name_offs[i] = (uint32_t)strtab.length;
        text_append_bytes(&strtab, exports[i].name, strlen(exports[i].name) + 1);
    }

    static const char shstr[] = "\0.text\0.data\0.rela.text\0.symtab\0.strtab\0.shstrtab";
    size_t shstr_len = sizeof(shstr);

    TextBuffer rela_buf = {0};
    for (int i = 0; i < rela_count; i++) {
        elf64_u64(&rela_buf, big_endian, relas[i].offset);
        uint64_t r_info = ((uint64_t)relas[i].sym_index << 32) | (uint64_t)relas[i].type;
        elf64_u64(&rela_buf, big_endian, r_info);
        elf64_u64(&rela_buf, big_endian, (uint64_t)relas[i].addend);
    }

    TextBuffer symtab = {0};
    elf64_emit_sym(&symtab, big_endian, 0, 0, 0, 0, 0, 0);
    elf64_emit_sym(&symtab, big_endian, 0, 0x03, 0, 1, 0, 0);
    elf64_emit_sym(&symtab, big_endian, 0, 0x03, 0, 2, 0, 0);
    for (int i = 0; i < export_count; i++) {
        uint8_t info = exports[i].is_function ? 0x12u : 0x11u;
        uint16_t shndx = exports[i].is_function ? 1u : 2u;
        elf64_emit_sym(&symtab, big_endian, name_offs[i], info, 0, shndx, exports[i].value, exports[i].size);
    }

    uint64_t text_off = 64;
    uint64_t data_off = (text_off + text_len + 7ULL) & ~7ULL;
    uint64_t rela_off = (data_off + data_len + 7ULL) & ~7ULL;
    uint64_t sym_off = (rela_off + rela_buf.length + 7ULL) & ~7ULL;
    uint64_t str_off = sym_off + symtab.length;
    uint64_t shstr_off = str_off + strtab.length;
    uint64_t shdr_off = (shstr_off + shstr_len + 7ULL) & ~7ULL;

    TextBuffer elf = {0};
    elf64_b1(&elf, 0x7F); elf64_b1(&elf, 'E'); elf64_b1(&elf, 'L'); elf64_b1(&elf, 'F');
    elf64_b1(&elf, 2); elf64_b1(&elf, big_endian ? 2 : 1); elf64_b1(&elf, 1); elf64_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { elf64_b1(&elf, 0); }
    elf64_u16(&elf, big_endian, 1);
    elf64_u16(&elf, big_endian, machine);
    elf64_u32(&elf, big_endian, 1);
    elf64_u64(&elf, big_endian, 0);
    elf64_u64(&elf, big_endian, 0);
    elf64_u64(&elf, big_endian, shdr_off);
    elf64_u32(&elf, big_endian, e_flags);
    elf64_u16(&elf, big_endian, 64);
    elf64_u16(&elf, big_endian, 0);
    elf64_u16(&elf, big_endian, 0);
    elf64_u16(&elf, big_endian, 64);
    elf64_u16(&elf, big_endian, 7);
    elf64_u16(&elf, big_endian, 6);

    if (text_len > 0) { text_append_bytes(&elf, text, text_len); }
    while (elf.length < data_off) { elf64_b1(&elf, 0); }
    if (data_len > 0) { text_append_bytes(&elf, data, data_len); }
    while (elf.length < rela_off) { elf64_b1(&elf, 0); }
    if (rela_buf.length > 0) { text_append_bytes(&elf, rela_buf.data, rela_buf.length); }
    while (elf.length < sym_off) { elf64_b1(&elf, 0); }
    text_append_bytes(&elf, symtab.data, symtab.length);
    text_append_bytes(&elf, strtab.data, strtab.length);
    text_append_bytes(&elf, shstr, shstr_len);
    while (elf.length < shdr_off) { elf64_b1(&elf, 0); }

    elf64_emit_shdr(&elf, big_endian, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    elf64_emit_shdr(&elf, big_endian, 1, 1, 6, 0, text_off, text_len, 0, 0, 16, 0);
    elf64_emit_shdr(&elf, big_endian, 7, 1, 3, 0, data_off, data_len, 0, 0, 8, 0);
    elf64_emit_shdr(&elf, big_endian, 13, 4, 0x40, 0, rela_off, rela_buf.length, 4, 1, 8, 24);
    elf64_emit_shdr(&elf, big_endian, 24, 2, 0, 0, sym_off, symtab.length, 5, 3, 8, 24);
    elf64_emit_shdr(&elf, big_endian, 32, 3, 0, 0, str_off, strtab.length, 0, 0, 1, 0);
    elf64_emit_shdr(&elf, big_endian, 40, 3, 0, 0, shstr_off, shstr_len, 0, 0, 1, 0);

    free(name_offs);
    free(strtab.data);
    free(rela_buf.data);
    free(symtab.data);
    return elf;
}
