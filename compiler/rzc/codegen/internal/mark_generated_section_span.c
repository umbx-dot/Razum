#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "common/arena.h"

void mark_generated_section_span(GeneratedAssembly *assembly, GeneratedObjectSection *section, size_t offset) {
    int count = assembly->section_spans.count;
    GeneratedObjectSection *last = count == 0 ? NULL : LIST_AT(assembly->section_spans, GeneratedSectionSpan, count - 1)->section;
    if (section != last) {
        GeneratedSectionSpan *span = arena_alloc(sizeof *span);
        *span = (GeneratedSectionSpan){section, offset};
        list_push(&assembly->section_spans, span);
    }
}
#endif
