#include "codegen/codegen.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/assembly_macros.h"
#include "common/arena.h"
#include "common/files.h"
#include "platform/filesystem.h"

static const AssemblyInclude *read_assembly_input(PointerList *inputs, const char *path, size_t length, size_t available) {
    const char *name = absolute_input_path(arena_copy_text(path, length));
    if (name == NULL) {
        return NULL;
    }
    for (int index = 0; index < inputs->count; index++) {
        const AssemblyInclude *input = LIST_AT(*inputs, AssemblyInclude, index);
        if (strcmp(input->path, name) == 0) {
            return input->length <= available ? input : NULL;
        }
    }
    size_t size = 0;
    const char *text = path_kind(name) == PATH_FILE ? read_file(name, &size) : NULL;
    if (text == NULL) {
        return NULL;
    }
    AssemblyInclude *input = arena_alloc(sizeof *input);
    *input = (AssemblyInclude){name, text, size};
    list_push(inputs, input);
    return size <= available ? input : NULL;
}

const AssemblyInclude *load_assembly_input(PointerList *inputs, const char *literal, size_t length, size_t available) {
    if (length <= 2) {
        return NULL;
    }
    if (*literal != '`') {
        return read_assembly_input(inputs, literal + 1, length - 2, available);
    }
    TextBuffer path = {0};
    bool valid = assembly_data_bytes(&path, literal) == literal + length && path.length != 0 &&
                 memchr(path.data, '\0', path.length) == NULL;
    const AssemblyInclude *input = valid ? read_assembly_input(inputs, path.data, path.length, available) : NULL;
    free(path.data);
    return input;
}

static bool expand_binary_range(AssemblyMacros *macros, TextBuffer *output, const AssemblyBinary *binary) {
    uint64_t offset = 0;
    uint64_t count = UINT64_MAX;
    if ((binary->offset != NULL &&
         (!evaluate_macro_expression(macros, binary->offset, binary->offset + binary->offset_length, &offset) ||
          offset > INT64_MAX)) ||
        (binary->count != NULL &&
         (!evaluate_macro_expression(macros, binary->count, binary->count + binary->count_length, &count) ||
          count > INT64_MAX))) {
        return false;
    }
    const AssemblyInclude *input = load_assembly_input(macros->inputs, binary->path, binary->path_length, macros->available_bytes);
    if (input == NULL) {
        return false;
    }
    macros->available_bytes -= input->length;
    size_t start = offset < input->length ? (size_t)offset : input->length;
    size_t bytes = input->length - start;
    if (count < bytes) {
        bytes = (size_t)count;
    }
    for (int index = 0; index < macros->inputs->count; index++) {
        if (macros->inputs->items[index] == input) {
            text_line(output, ASSEMBLY_BINARY_MARKER "%d %zu %zu", index, start, bytes);
            return true;
        }
    }
    return false;
}

static bool expand_assembly_binary(AssemblyMacros *macros, TextBuffer *output, const char *arguments, const char *end) {
    AssemblyBinary binary;
    if (parse_assembly_binary(arguments, end, &binary)) {
        return expand_binary_range(macros, output, &binary);
    }
    TextBuffer expanded = {0};
    bool valid = expand_assembly_tokens(&expanded, macros, arguments, end, ASSEMBLY_EXPAND_USE);
    if (valid) {
        const char *limit = expanded.data + expanded.length;
        const char *start = expanded.data;
        while (start < limit && (*start == ' ' || *start == '\t' || *start == '\r')) {
            start++;
        }
        valid = parse_assembly_binary(start, limit, &binary) && expand_binary_range(macros, output, &binary);
    }
    free(expanded.data);
    return valid;
}

bool expand_assembly_binary_line(AssemblyMacros *macros, TextBuffer *output, const char *line, size_t length, bool *matched) {
    size_t label_length;
    const char *arguments = assembly_binary_line_arguments(line, length, &label_length);
    *matched = arguments != NULL;
    if (!*matched || !macros->active) {
        return true;
    }
    const char *end = line + assembly_visible_length(line, length);
    if (arguments > end) {
        return false;
    }
    if (label_length != 0) {
        text_append_bytes(output, line, label_length);
        text_append_bytes(output, "\n", 1);
    }
    return expand_assembly_binary(macros, output, arguments, end);
}
