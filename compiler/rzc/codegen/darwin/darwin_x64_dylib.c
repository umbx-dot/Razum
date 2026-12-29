#include "codegen/darwin/darwin.h"
#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static bool all_defined(const GeneratedAssembly *assembly) {
    for (int i = 0; i < assembly->labels.count; i++) {
        if (!LIST_AT(assembly->labels, GeneratedSymbol, i)->defined) {
            return false;
        }
    }
    return true;
}

static char *prefixed(const char *prefix, const char *name) {
    size_t len = strlen(prefix) + strlen(name) + 1u;
    char *out = arena_alloc(len);
    snprintf(out, len, "%s%s", prefix, name);
    return out;
}

static void release_asm(GeneratedAssembly *assembly) {
    free(assembly->runtime_constants.items);
    free(assembly->constants.items);
    free(assembly->declared_externals.items);
    free(assembly->referenced_externals.items);
    free(assembly->object_sections.items);
    free(assembly->section_spans.items);
    free(assembly->label_slots);
    free(assembly->labels.items);
    free(assembly->program.instructions.data);
    free(assembly->program.data.data);
    free(assembly->program.imports.data);
    free(assembly->program.import_libraries.data);
    free(assembly->program.import_symbols.data);
}

TextBuffer encode_generated_dylib(const Program *program, const TextBuffer *wrappers, const TextBuffer *functions,
                                  const TextBuffer *data, const LinkResult *link, const char *dylib_name,
                                  const PointerList *inputs) {
    PointerList darwin_imports = {0};
    for (int i = 0; i < link->imports.count; i++) {
        arena_list_push(&darwin_imports, link->imports.items[i]);
    }
    if (darwin_imports.count == 0) {
        arena_list_push(&darwin_imports, (void *)"libSystem@_exit");
    }
    GeneratedAssembly assembly = {
        .program = {.windows = true, .darwin = true, .label_count = ENCODER_FUNCTION_LABEL},
        .imports = &darwin_imports, .inputs = inputs
    };
    TextBuffer runtime_code = {0};
    TextBuffer runtime_data = {0};
    TextBuffer runtime_bss = {0};
    TextBuffer runtime_readonly = {0};
    TextBuffer image = {0};
    if (generated_foreign_imports(&assembly) &&
        generated_runtime(&assembly, &link->units, &runtime_code, &runtime_data, &runtime_bss, &runtime_readonly) &&
        parse_generated_lines(&assembly, wrappers->data, wrappers->length) &&
        parse_generated_lines(&assembly, functions->data, functions->length) &&
        parse_generated_lines(&assembly, runtime_code.data, runtime_code.length) &&
        generated_data(&assembly, runtime_data.data, runtime_data.length) &&
        generated_data(&assembly, data->data, data->length) &&
        generated_bss(&assembly, &runtime_bss) && generated_readonly(&assembly, &runtime_readonly) &&
        all_defined(&assembly)) {
        size_t icount = assembly.program.instructions.length / sizeof(EncoderInstruction);
        EncoderInstruction *insns = (EncoderInstruction *)assembly.program.instructions.data;
        size_t lib_cnt = assembly.program.import_libraries.length / sizeof(EncoderPeLibrary);
        size_t imp_cnt = assembly.program.import_symbols.length / sizeof(EncoderPeImport);
        size_t cap = 8192u + icount * 15u + assembly.program.data.length + assembly.program.extra_code_padding +
                     (size_t)internal_import_reserve(&assembly.program, lib_cnt, imp_cnt);
        uint8_t *pe = arena_alloc(cap);
        int32_t *positions = arena_alloc((size_t)assembly.program.label_count * sizeof *positions);
        int pe_size = rzc_encode_imported_windows(
            pe, (int64_t)cap, insns, (int64_t)icount, (uint8_t *)assembly.program.data.data,
            (int64_t)assembly.program.data.length, positions, assembly.program.label_count,
            (EncoderPeLibrary *)assembly.program.import_libraries.data, (int64_t)lib_cnt,
            (EncoderPeImport *)assembly.program.import_symbols.data, (int64_t)imp_cnt,
            (uint8_t *)assembly.program.imports.data, (int64_t)assembly.program.imports.length, false);
        if (pe_size > 0) {
            size_t count = (size_t)darwin_imports.count;
            const char **syms = arena_alloc(count * sizeof *syms);
            for (size_t i = 0; i < count; i++) {
                const char *ref = LIST_AT(darwin_imports, const char, (int)i);
                const char *sep = strchr(ref, '@');
                syms[i] = sep != NULL ? sep + 1 : ref;
            }
            size_t rcount = 0;
            for (size_t i = 0; i < icount; i++) {
                rcount += insns[i].operation == ENCODER_DATA_POINTER;
            }
            uint32_t *rebases = rcount > 0 ? arena_alloc(rcount * sizeof *rebases) : NULL;
            size_t r = 0;
            for (size_t i = 0; i < icount; i++) {
                if (insns[i].operation == ENCODER_DATA_POINTER) {
                    rebases[r++] = insns[i].second;
                }
            }
            size_t max_exp = (size_t)(program->functions.count + program->globals.count);
            MachOExport *exports = max_exp > 0 ? arena_alloc(max_exp * sizeof *exports) : NULL;
            size_t ecount = 0;
            for (int i = 0; i < program->functions.count; i++) {
                const Function *fn = LIST_AT(program->functions, Function, i);
                if (!fn->is_exported) {
                    continue;
                }
                GeneratedSymbol *sym = generated_label(&assembly, prefixed("$", fn->name));
                if (sym != NULL && sym->defined && positions[sym->value] > 0) {
                    uint64_t rva = 0x1000u + (uint64_t)(positions[sym->value] - 1) - 0x200u;
                    exports[ecount++] = (MachOExport){.name = prefixed("_", fn->name), .rva = rva, .sect = 1u};
                }
            }
            for (int i = 0; i < program->globals.count; i++) {
                const GlobalVariable *var = LIST_AT(program->globals, GlobalVariable, i);
                if (!var->is_exported) {
                    continue;
                }
                GeneratedSymbol *sym = generated_label(&assembly, var->symbol->label);
                if (sym == NULL || !sym->defined) {
                    continue;
                }
                for (size_t k = 0; k < icount; k++) {
                    if (insns[k].operation == ENCODER_DATA_LABEL && insns[k].first == sym->value) {
                        exports[ecount++] = (MachOExport){.name = prefixed("_", var->name), .rva = insns[k].second, .sect = 2u};
                        break;
                    }
                }
            }
            image = darwin_pe64_to_macho(program->target, dylib_name, pe, (size_t)pe_size, syms, count, rebases, rcount, exports, ecount);
        }
    }
    free(runtime_code.data);
    free(runtime_data.data);
    free(runtime_bss.data);
    free(runtime_readonly.data);
    release_asm(&assembly);
    return image;
}
#endif
