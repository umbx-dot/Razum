#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EncoderInstruction EncoderInstruction;
typedef struct EncoderObjectSymbol EncoderObjectSymbol;
typedef struct EncoderPeLibrary EncoderPeLibrary;
typedef struct EncoderPeImport EncoderPeImport;
typedef struct Riscv64Instruction Riscv64Instruction;
typedef struct EncoderObjectSection EncoderObjectSection;

struct EncoderInstruction {
    int32_t operation;
    int32_t first;
    uint32_t second;
    int32_t fixup;
    uint32_t extra;
    int32_t symbol;
};

struct EncoderObjectSymbol {
    int32_t label;
    int32_t name;
    int32_t size;
    int32_t section;
};

struct EncoderPeLibrary {
    int32_t name;
    int32_t count;
    int32_t first_slot;
};

struct EncoderPeImport {
    int32_t name;
    int32_t slot;
};

struct Riscv64Instruction {
    uint32_t bits;
    int32_t destination;
    int32_t source;
    int32_t other;
    int32_t immediate;
    bool raw;
};

struct EncoderObjectSection {
    int32_t name;
    int32_t name_length;
    uint32_t flags;
    int32_t alignment;
    int32_t first_instruction;
    int32_t offset;
    int32_t size;
    int32_t reloc_offset;
    int32_t reloc_size;
};

int32_t rzc_encode_arm64_library(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, EncoderObjectSymbol *symbols, int64_t symbols_length, uint8_t *names, int64_t names_length, uint8_t *soname, int64_t soname_length, uint8_t *globals, int64_t globals_length, int32_t zero_length, uint64_t *pointer_fixups, int64_t pointer_fixups_length);
int32_t rzc_encode_dll(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, EncoderObjectSymbol *symbols, int64_t symbols_length, uint8_t *names, int64_t names_length, uint8_t *dll_name, int64_t dll_name_length, uint8_t *imports, int64_t imports_length, bool window_program);
int32_t rzc_encode_imported_dll(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, EncoderObjectSymbol *symbols, int64_t symbols_length, uint8_t *export_names, int64_t export_names_length, uint8_t *dll_name, int64_t dll_name_length, EncoderPeLibrary *libraries, int64_t libraries_length, EncoderPeImport *imports, int64_t imports_length, uint8_t *import_names, int64_t import_names_length, bool window_program);
int32_t rzc_encode_imported_windows(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, EncoderPeLibrary *libraries, int64_t libraries_length, EncoderPeImport *imports, int64_t imports_length, uint8_t *names, int64_t names_length, bool window_program);
int32_t rzc_encode_linux(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, bool separate_data, bool readonly);
int32_t rzc_encode_linux_arm64(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, uint8_t *globals, int64_t globals_length, int32_t zero_length, uint64_t *pointer_fixups, int64_t pointer_fixups_length);
int32_t rzc_encode_linux_riscv64(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, Riscv64Instruction *words, int64_t words_length, uint8_t *widths, int64_t widths_length, uint8_t *globals, int64_t globals_length, int32_t zero_length, uint64_t *pointer_fixups, int64_t pointer_fixups_length);
int32_t rzc_encode_named_object(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, EncoderObjectSymbol *symbols, int64_t symbols_length, uint8_t *names, int64_t names_length, EncoderObjectSection *sections, int64_t sections_length, uint8_t *section_names, int64_t section_names_length, int32_t *label_sections, int64_t label_sections_length, bool windows);
int32_t rzc_encode_object(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, EncoderObjectSymbol *symbols, int64_t symbols_length, uint8_t *names, int64_t names_length, bool windows);
int32_t rzc_encode_riscv64_library(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, Riscv64Instruction *words, int64_t words_length, uint8_t *widths, int64_t widths_length, EncoderObjectSymbol *symbols, int64_t symbols_length, uint8_t *names, int64_t names_length, uint8_t *soname, int64_t soname_length, uint8_t *globals, int64_t globals_length, int32_t zero_length, uint64_t *pointer_fixups, int64_t pointer_fixups_length);
int32_t rzc_encode_shared(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, EncoderObjectSymbol *symbols, int64_t symbols_length, uint8_t *names, int64_t names_length, uint8_t *soname, int64_t soname_length);
int32_t rzc_encode_windows(uint8_t *image, int64_t image_length, EncoderInstruction *instructions, int64_t instructions_length, uint8_t *data, int64_t data_length, int32_t *labels, int64_t labels_length, uint8_t *imports, int64_t imports_length, int32_t import_mode, bool separate_data, bool window_program);
int32_t rzc_pe_import_slot(int32_t index);
int32_t encode_linux_riscv64(Riscv64Instruction *instructions, int64_t instructions_length, uint8_t *literals, int64_t literals_length, uint8_t *image, int64_t image_length, int32_t entry);
int32_t rzc_lower_riscv64(EncoderInstruction *instructions, int64_t instructions_length, int32_t *labels, int64_t labels_length, Riscv64Instruction *words, int64_t words_length, uint8_t *widths, int64_t widths_length, int32_t data_size);
bool rzc_pe_linked_imports_fit(int32_t name_bytes, int32_t count);

#ifdef __cplusplus
}
#endif
