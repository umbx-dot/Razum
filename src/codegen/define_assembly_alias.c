#include "codegen/assembly_macros.h"

#include <string.h>

#include "codegen/codegen.h"
#include "common/arena.h"

static const char *skip_space(const char *line, const char *end) {
    while (line < end && (*line == ' ' || *line == '\t' || *line == '\r')) {
        line++;
    }
    return line;
}

static const char *alias_target_end(const char *target, const char *end) {
    if (end - target > 2 && target[0] == '%' && target[1] == '$') {
        const char *context = target + 2;
        while (context < end && *context == '$') {
            context++;
        }
        return assembly_macro_name_end(context, end);
    }
    const char *next = target;
    while (next < end) {
        char ch = assembly_ascii_lower(*next);
        if (!(ch >= 'a' && ch <= 'z') && !(next != target && ch >= '0' && ch <= '9') && strchr("_.$@#~?", ch) == NULL) {
            break;
        }
        next++;
    }
    return next == target ? NULL : next;
}

void remove_assembly_aliases(AssemblyMacros *macros, AssemblyTokenSpan name) {
    int index;
    while ((index = assembly_define_index(&macros->aliases, name.text, name.length)) >= 0) {
        remove_assembly_define(&macros->aliases, index);
    }
}

bool define_assembly_alias(AssemblyMacros *macros, AssemblyDefinition command, AssemblyTokenSpan name,
                           const char *line, const char *end, size_t context_key) {
    const char *target = skip_space(line, end);
    if (command.kind == ASSEMBLY_UNDEFALIAS) {
        if (target != end) {
            return false;
        }
        remove_assembly_aliases(macros, name);
        return true;
    }
    if (target == line || target == end) {
        return false;
    }
    const char *next = alias_target_end(target, end);
    if (next == NULL || skip_space(next, end) != end) {
        return false;
    }
    AssemblyDefine *entry = arena_alloc(sizeof *entry);
    *entry = (AssemblyDefine){.name = arena_copy_text(name.text, name.length), .name_length = name.length,
        .value = arena_copy_text(target, (size_t)(next - target)), .value_length = (size_t)(next - target),
        .arity = -1, .context_key = context_key, .insensitive = command.insensitive};
    remove_assembly_aliases(macros, name);
    int existing;
    while ((existing = assembly_define_index(&macros->defines, name.text, name.length)) >= 0) {
        remove_assembly_define(&macros->defines, existing);
    }
    list_push(&macros->aliases, entry);
    return true;
}
