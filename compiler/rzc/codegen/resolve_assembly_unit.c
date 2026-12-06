#include "codegen/codegen.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/assembly_macros.h"
#include "common/arena.h"

const AsmUnit *resolve_assembly_unit(const AsmUnit *unit, void *context) {
    AssemblyResolution *resolution = context;
    bool overlap = assembly_macros_overlap(&resolution->defines, unit->text) ||
                   (!resolution->aliases_disabled && assembly_macros_overlap(&resolution->aliases, unit->text));
    if (strncmp(unit->origin, "<rzc>/", 6) == 0) {
        static const char section_tokens[] = "section .data align .text";
        resolution->legacy |= overlap || assembly_macros_overlap(&resolution->defines, section_tokens) ||
                              (!resolution->aliases_disabled && assembly_macros_overlap(&resolution->aliases, section_tokens));
        return unit;
    }
    if (!overlap && strchr(unit->text, '%') == NULL && !assembly_mentions_binary(unit->text)) {
        return unit;
    }
    if (!native_user_assembly_syntax(unit->text, true, ASSEMBLY_INPUT_MACROS)) {
        resolution->legacy = true;
        return unit;
    }
    TextBuffer source = {.data = (char *)unit->text, .length = strlen(unit->text)};
    TextBuffer expanded = {0};
    const AsmUnit *result = unit;
    if (preprocess_assembly(&source, &expanded, resolution) &&
        native_user_assembly_syntax(expanded.data, true, ASSEMBLY_INPUT_EXPANDED)) {
        AsmUnit *resolved = arena_alloc(sizeof *resolved);
        *resolved = (AsmUnit){unit->origin, arena_copy_text(expanded.data, expanded.length), unit};
        result = resolved;
    } else {
        resolution->legacy = true;
    }
    free(expanded.data);
    return result;
}
