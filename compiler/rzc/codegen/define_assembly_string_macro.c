#include "codegen/assembly_macros.h"

#include <stdio.h>
#include <stdlib.h>

#include "codegen/codegen.h"
#include "common/arena.h"

static bool horizontal_space(char value) {
    return value == ' ' || value == '\t' || value == '\r';
}

static const char *skip_space(const char *text, const char *end) {
    while (text < end && horizontal_space(*text)) {
        text++;
    }
    return text;
}

static const char *read_literal(TextBuffer *bytes, const char *text, const char *end) {
    text = skip_space(text, end);
    if (text == end || (*text != '\'' && *text != '"' && *text != '`')) {
        return NULL;
    }
    return assembly_data_bytes(bytes, text);
}

static bool concatenate(TextBuffer *bytes, const char *text, const char *end) {
    text = skip_space(text, end);
    while (text < end) {
        if (*text == ',') {
            text++;
        }
        text = read_literal(bytes, text, end);
        if (text == NULL) {
            return false;
        }
        text = skip_space(text, end);
    }
    return true;
}

static bool slice_bytes(AssemblyTokenSpan *slice, char *text, const char *end) {
    text = (char *)skip_space(text, end);
    if (text < end && *text == ',') {
        text++;
    }
    char *comma = assembly_operand_comma(text);
    uint64_t count = 1;
    if (comma != NULL) {
        *comma++ = '\0';
        if (!assembly_integer_expression(comma, &count)) {
            return false;
        }
    }
    uint64_t start;
    if (!assembly_integer_expression(text, &start)) {
        return false;
    }
    uint64_t first = start == 0 || start > INT64_MAX ? 0 : start - 1;
    if (first < slice->length) {
        uint64_t remaining = slice->length - first;
        if (count > INT64_MAX) {
            uint64_t trim = UINT64_MAX - count;
            slice->length = trim >= remaining ? 0 : (size_t)(remaining - trim);
        } else {
            slice->length = (size_t)(count < remaining ? count : remaining);
        }
        slice->text += (size_t)first;
    } else {
        slice->length = 0;
    }
    return true;
}

static bool stringify(TextBuffer *bytes, const char *text, const char *end) {
    text = skip_space(text, end);
    const char *start = text;
    while (text < end) {
        if (*text == '\'' || *text == '"' || *text == '`') {
            text = assembly_quote_end(text, end);
            if (text == NULL) {
                return false;
            }
        } else if (horizontal_space(*text)) {
            text_append_bytes(bytes, start, (size_t)(text - start));
            text = skip_space(text, end);
            text_append_bytes(bytes, " ", 1);
            start = text;
        } else {
            text++;
        }
    }
    if (text > start) {
        text_append_bytes(bytes, start, (size_t)(text - start));
    }
    return true;
}

static bool append_decoded_tokens(TextBuffer *definition, const TextBuffer *bytes) {
    if (bytes->length == 0) {
        return true;
    }
    for (size_t index = 0; index < bytes->length; index++) {
        unsigned char byte = (unsigned char)bytes->data[index];
        if (byte < 32 && byte != '\a' && byte != '\b' && byte != '\t' && byte != 27) {
            return false;
        }
    }
    size_t length = assembly_visible_length(bytes->data, bytes->length);
    while (length != 0 && horizontal_space(bytes->data[length - 1])) {
        length--;
    }
    text_append_bytes(definition, bytes->data, length);
    return true;
}

static bool generate_value(TextBuffer *definition, AssemblyDefinitionKind kind, TextBuffer *expanded) {
    TextBuffer bytes = {0};
    const char *end = expanded->data + expanded->length;
    const char *rest = NULL;
    bool valid;
    if (kind == ASSEMBLY_DEFSTR) {
        valid = stringify(&bytes, expanded->data, end);
    } else {
        rest = read_literal(&bytes, expanded->data, end);
        valid = rest != NULL && (kind != ASSEMBLY_STRCAT || concatenate(&bytes, rest, end));
    }
    if (valid && kind == ASSEMBLY_STRLEN) {
        char number[32];
        int digits = snprintf(number, sizeof number, "%zu", bytes.length);
        text_append_bytes(definition, number, (size_t)digits);
    } else if (valid && kind == ASSEMBLY_DEFTOK) {
        valid = append_decoded_tokens(definition, &bytes);
    } else if (valid) {
        AssemblyTokenSpan slice = {bytes.data, bytes.length};
        valid = kind != ASSEMBLY_SUBSTR || slice_bytes(&slice, (char *)rest, end);
        if (valid) {
            append_assembly_macro_literal(definition, slice.text, slice.length);
        }
    }
    free(bytes.data);
    return valid && definition->length <= ASSEMBLY_MACRO_BYTES;
}

bool define_assembly_string_macro(AssemblyMacros *macros, AssemblyDefinition command, const char *name, const char *end) {
    const char *tail = name;
    while (tail < end && !horizontal_space(*tail)) {
        tail++;
    }
    const char *source = skip_space(tail, end);
    if (name == tail || (source == end && command.kind != ASSEMBLY_DEFSTR)) {
        return false;
    }
    TextBuffer expanded = {0};
    TextBuffer definition = {0};
    text_append_bytes(&definition, name, (size_t)(tail - name));
    text_append_bytes(&definition, " ", 1);
    AssemblyTokenExpansion mode = command.kind == ASSEMBLY_DEFSTR ? ASSEMBLY_EXPAND_STRINGIFY : ASSEMBLY_EXPAND_USE;
    bool valid = expand_assembly_tokens(&expanded, macros, source, end, mode) && generate_value(&definition, command.kind, &expanded);
    if (valid) {
        const char *saved = arena_copy_text(definition.data, definition.length);
        const char *limit = saved + definition.length;
        command.kind = ASSEMBLY_DEFINE;
        valid = tail - name > 2 && name[0] == '%' && name[1] == '$' ?
            define_assembly_context_macro(macros, command, saved, limit) : define_assembly_macro(macros, command, saved, limit, 0);
    }
    free(expanded.data);
    free(definition.data);
    return valid;
}
