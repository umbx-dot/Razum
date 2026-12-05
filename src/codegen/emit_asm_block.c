#include "codegen/codegen.h"

#include <string.h>

#include "codegen/assembly_macros.h"
static bool is_blank(const char *line, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (line[index] != ' ' && line[index] != '\t' && line[index] != '\r') {
            return false;
        }
    }
    return true;
}

static size_t indentation(const char *line, size_t length) {
    size_t count = 0;
    while (count < length && (line[count] == ' ' || line[count] == '\t')) {
        count++;
    }
    return count;
}

static size_t common_indentation(const char *text) {
    size_t smallest = (size_t)-1;
    for (const char *line = text; *line != '\0';) {
        size_t length = strcspn(line, "\n");
        if (!is_blank(line, length)) {
            size_t indent = indentation(line, length);
            smallest = indent < smallest ? indent : smallest;
        }
        line += length + (line[length] == '\n');
    }
    return smallest == (size_t)-1 ? 0 : smallest;
}

static bool reserved_macro_label(const char *line, const char *end) {
    while ((size_t)(end - line) >= sizeof ASSEMBLY_MACRO_LOCAL_PREFIX - 1) {
        const char *dot = memchr(line, '.', (size_t)(end - line) - sizeof ASSEMBLY_MACRO_LOCAL_PREFIX + 2);
        if (dot == NULL) {
            break;
        }
        if (memcmp(dot, ASSEMBLY_MACRO_LOCAL_PREFIX, sizeof ASSEMBLY_MACRO_LOCAL_PREFIX - 1) == 0) {
            return true;
        }
        line = dot + 1;
    }
    return false;
}

static bool native_user_line(const char *line, size_t length, bool external, AssemblyInput input, bool *has_global, bool allow_label) {
    size_t visible = assembly_visible_length(line, length);
    if (memchr(line + visible, '\\', length - visible) != NULL) {
        return false;
    }
    if (assembly_include_arguments(line, visible) != NULL) {
        return true;
    }
    length = visible;
    size_t leading = indentation(line, length);
    line += leading;
    length -= leading;
    while (length != 0 && (line[length - 1] == ' ' || line[length - 1] == '\t' || line[length - 1] == '\r')) {
        length--;
    }
    if (length == 0) {
        return true;
    }
    if (input != ASSEMBLY_INPUT_EXPANDED && reserved_macro_label(line, line + length)) {
        return false;
    }
    if (*line == '%' && assembly_macro_directive(line, length)) {
        return true;
    }
    if (external && assembly_ascii_lower(*line) == 's' &&
        (assembly_section(line, length, NULL) != ASSEMBLY_SECTION_DEFAULT || assembly_elf_section(line, length, NULL) ||
         assembly_coff_section(line, length, NULL))) {
        return true;
    }
    if ((input == ASSEMBLY_INPUT_EXPANDED && length >= sizeof ASSEMBLY_BINARY_MARKER - 1 &&
         memcmp(line, ASSEMBLY_BINARY_MARKER, sizeof ASSEMBLY_BINARY_MARKER - 1) == 0) ||
        assembly_binary_arguments(line, length) != NULL) {
        return true;
    }
    size_t label_length = assembly_label_width(line, length);
    bool label = label_length != 0;
    if (label && !allow_label) {
        return false;
    }
    size_t prefix = 0;
    if (label_length > 1 && line[0] == '.' && line[1] != '@' && line[1] != '.') {
        prefix = 1;
    } else if (label_length > 2 && input == ASSEMBLY_INPUT_MACROS && line[0] == '%' && line[1] == '%') {
        prefix = 2;
    } else if (label_length > 2 && input == ASSEMBLY_INPUT_MACROS && line[0] == '%' && line[1] == '$') {
        prefix = 2;
        while (prefix < label_length && line[prefix] == '$') {
            prefix++;
        }
        if (prefix == label_length) {
            return false;
        }
    } else if (label_length >= sizeof ASSEMBLY_MACRO_LOCAL_PREFIX && input == ASSEMBLY_INPUT_EXPANDED &&
               memcmp(line, ASSEMBLY_MACRO_LOCAL_PREFIX, sizeof ASSEMBLY_MACRO_LOCAL_PREFIX - 1) == 0) {
        prefix = sizeof ASSEMBLY_MACRO_LOCAL_PREFIX - 1;
    }
    if (label && prefix == 0 && (!external || label_length <= 3 || memcmp(line, "rz@", 3) != 0)) {
        return false;
    }
    if (prefix == 1 && external && !*has_global) {
        return false;
    }
    size_t content = label ? label_length : length;
    for (size_t index = prefix; index < content; index++) {
        unsigned char c = (unsigned char)line[index];
        if (!label && (c == '\'' || c == '"' || c == '`')) {
            const char *end = assembly_quote_end(line + index, line + content);
            if (end == NULL) {
                return false;
            }
            index = (size_t)(end - line) - 1;
            continue;
        }
        if (input == ASSEMBLY_INPUT_MACROS && c == '%' && index + 1 < content && line[index + 1] == '{') {
            int first, last;
            const char *end = assembly_braced_arguments(line + index + 1, line + content, &first, &last);
            if (end == NULL) {
                return false;
            }
            index = (size_t)(end - line) - 1;
            continue;
        }
        bool name = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '@';
        if (!name && (label || strchr(" \t.$[]+-,*()~!&|^%<>/=", c) == NULL)) {
            return false;
        }
    }
    if (label) {
        *has_global |= prefix == 0;
        size_t statement = label_length + 1;
        return statement == length || native_user_line(line + statement, length - statement, external, input, has_global, false);
    }
    const char *end = line + length;
    const char *start = line;
    if (input == ASSEMBLY_INPUT_MACROS && length > 2 && line[0] == '%' && line[1] == '$') {
        start = line + 2;
        while (start < end && *start == '$') {
            start++;
        }
    }
    const char *name = assembly_macro_name_end(start, end);
    return name != NULL && (name == end || *name == ' ' || *name == '\t' ||
                            (input != ASSEMBLY_INPUT_EXPANDED && *name == '(' && end[-1] == ')'));
}

bool native_user_assembly_syntax(const char *text, bool external, AssemblyInput input) {
    bool has_global = false;
    for (const char *line = text; *line != '\0';) {
        size_t length = strcspn(line, "\n");
        if (!native_user_line(line, length, external, input, &has_global, true)) {
            return false;
        }
        line += length + (line[length] == '\n');
    }
    return true;
}

static bool uses_named_macros(const char *directive) {
    for (; directive != NULL; directive = strchr(directive + 1, '%')) {
        if (assembly_word_matches(directive, "%macro", 6) || assembly_word_matches(directive, "%imacro", 7) ||
            assembly_word_matches(directive, "%define", 7) ||
            assembly_word_matches(directive, "%xdefine", 8) || assembly_word_matches(directive, "%idefine", 8) ||
            assembly_word_matches(directive, "%ixdefine", 9) || assembly_word_matches(directive, "%include", 8) ||
            assembly_word_matches(directive, "%defalias", 9) || assembly_word_matches(directive, "%idefalias", 10) ||
            assembly_word_matches(directive, "%push", 5)) {
            return true;
        }
    }
    return false;
}

void emit_asm_block(FunctionContext *context, const char *text) {
    static const char embedded[] = "<rzc>/libraries/";
    if (!context->function->is_library || strncmp(context->function->source_path, embedded, sizeof embedded - 1) != 0) {
        const char *directive = strchr(text, '%');
        context->program->has_named_assembly_macros = context->program->has_named_assembly_macros || uses_named_macros(directive);
        AssemblyInput input = context->program->has_named_assembly_macros ? ASSEMBLY_INPUT_MACROS : ASSEMBLY_INPUT_RAW;
        if (!native_user_assembly_syntax(text, false, input)) {
            context->program->requires_legacy_inline_assembly = true;
        }
        context->program->has_assembly_preprocessor |= directive != NULL || assembly_mentions_binary(text);
    }
    size_t drop = common_indentation(text);
    for (const char *line = text; *line != '\0';) {
        size_t length = strcspn(line, "\n");
        if (!is_blank(line, length)) {
            const char *start = line + drop;
            size_t visible = length - drop;
            while (visible > 0 && start[visible - 1] == '\r') {
                visible--;
            }
            const char *indent = assembly_label_width(start, visible) != 0 ? "" : "    ";
            text_line(&context->body, "%s%.*s", indent, (int)visible, start);
        }
        line += length + (line[length] == '\n');
    }
}
