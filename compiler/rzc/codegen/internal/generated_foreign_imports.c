#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <ctype.h>
#include <limits.h>
#include <string.h>

#include "common/arena.h"

typedef struct {
    const char *name;
    size_t length;
} LibraryName;

static bool same_library(LibraryName known, const char *name, size_t length) {
    if (known.length != length) {
        return false;
    }
    for (size_t index = 0; index < length; index++) {
        if (tolower((unsigned char)known.name[index]) != tolower((unsigned char)name[index])) {
            return false;
        }
    }
    return true;
}

bool generated_foreign_imports(GeneratedAssembly *assembly) {
    const PointerList *references = assembly->imports;
    if (references->count == 0) {
        return true;
    }
    if (references->count >= INT_MAX / 2) {
        return false;
    }
    bool qualified = false;
    size_t name_bytes = 0;
    for (int index = 0; index < references->count && !qualified; index++) {
        const char *name = LIST_AT(*references, const char, index);
        qualified = strchr(name, '@') != NULL;
        name_bytes += strlen(name) + 1;
    }
    if (!qualified && name_bytes <= INT_MAX && rzc_pe_linked_imports_fit((int)name_bytes, references->count)) {
        return true;
    }
    size_t count = (size_t)references->count;
    LibraryName *names = arena_alloc(count * sizeof *names);
    EncoderPeLibrary *libraries = arena_alloc(count * sizeof *libraries);
    EncoderPeImport *imports = arena_alloc(count * sizeof *imports);
    int *owners = arena_alloc(count * sizeof *owners);
    int library_count = 0;
    TextBuffer *strings = &assembly->program.imports;
    for (int index = 0; index < references->count; index++) {
        const char *reference = LIST_AT(*references, const char, index);
        const char *separator = strchr(reference, '@');
        const char *dll = separator == NULL ? "kernel32" : reference;
        size_t length = separator == NULL ? sizeof "kernel32" - 1 : (size_t)(separator - reference);
        const char *function = separator == NULL ? reference : separator + 1;
        size_t function_length = strlen(function);
        if (length == 0 || function_length == 0 || strings->length + length + function_length + 6 >= INT_MAX) {
            return false;
        }
        int group = 0;
        for (; group < library_count; group++) {
            if (same_library(names[group], dll, length)) {
                break;
            }
        }
        if (group == library_count) {
            names[group] = (LibraryName){.name = dll, .length = length};
            libraries[group].name = (int32_t)strings->length;
            text_append_bytes(strings, dll, length);
            text_append_bytes(strings, ".dll", sizeof ".dll");
            library_count++;
        }
        owners[index] = group;
        imports[index].name = (int32_t)strings->length;
        imports[index].slot = libraries[group].count++;
        text_append_bytes(strings, function, function_length + 1);
    }
    int slot = 0;
    for (int index = 0; index < library_count; index++) {
        libraries[index].first_slot = slot;
        slot += libraries[index].count + 1;
    }
    for (int index = 0; index < references->count; index++) {
        imports[index].slot += libraries[owners[index]].first_slot;
    }
    text_append_bytes(&assembly->program.import_libraries, (const char *)libraries, (size_t)library_count * sizeof *libraries);
    text_append_bytes(&assembly->program.import_symbols, (const char *)imports, count * sizeof *imports);
    return true;
}
#endif
