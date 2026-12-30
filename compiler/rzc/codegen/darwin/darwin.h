#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/target.h"
#include "common/text_buffer.h"
#include "syntax/syntax.h"

typedef struct {
    uint64_t rva;
    uint64_t value;
    bool is_bind;
} MachOFixup;

typedef struct {
    const char *name;
    uint64_t rva;
    uint8_t sect;
} MachOExport;

typedef struct {
    Target target;
    bool arm64;
    const char *dylib_name;
    const uint8_t *text_bytes;
    size_t text_size;
    uint64_t text_rva;
    const uint8_t *rodata_bytes;
    size_t rodata_size;
    uint64_t rodata_rva;
    uint64_t text_seg_size;
    uint8_t *data_bytes;
    size_t data_seg_size;
    uint64_t data_rva;
    uint64_t data_sec_rva;
    uint64_t data_sec_size;
    uint64_t got_rva;
    uint64_t got_size;
    uint64_t entry_off;
    const char *const *imports;
    size_t import_count;
    const char *const *extra_dylibs;
    size_t extra_dylib_count;
    const uint8_t *import_ordinals;
    const MachOFixup *fixups;
    size_t fixup_count;
    const MachOExport *exports;
    size_t export_count;
} MachOInput;

const char *darwin_map_dylib(const char *dll);
const char *darwin_c_symbol(const char *sym);
void darwin_sha256(const uint8_t *data, size_t len, uint8_t out[32]);
TextBuffer darwin_build_fixups(const MachOInput *in, uint8_t *data_buf);
TextBuffer darwin_build_exports_trie(const MachOExport *exports, size_t count);
void darwin_build_symtab(const MachOExport *exports, size_t count, uint64_t base,
                         TextBuffer *syms, TextBuffer *strs);
size_t darwin_codesign_size(size_t code_limit, const char *ident);
TextBuffer darwin_build_codesign(const uint8_t *image, size_t code_limit, uint64_t text_size,
                                 const char *ident, bool is_dylib);
TextBuffer darwin_build_macho(const MachOInput *in);
TextBuffer darwin_pe64_to_macho_ex(Target target, const char *dylib_name, const uint8_t *pe, size_t pe_len,
                                   const char *const *imports, size_t import_count,
                                   const char *const *extra_dylibs, size_t extra_dylib_count,
                                   const uint8_t *import_ordinals,
                                   const uint32_t *rebase_data_offsets, size_t rebase_count,
                                   const MachOExport *exports, size_t export_count);
TextBuffer darwin_pe64_to_macho(Target target, const char *dylib_name, const uint8_t *pe, size_t pe_len,
                                const char *const *imports, size_t import_count,
                                const uint32_t *rebase_data_offsets, size_t rebase_count,
                                const MachOExport *exports, size_t export_count);
TextBuffer emit_darwin_arm64_program(const Program *program, const char *shared_name, const Program *runtime,
                                     const PointerList *units, const char **listing);
