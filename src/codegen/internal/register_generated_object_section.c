#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

#include "common/arena.h"

GeneratedObjectSection *register_generated_object_section(GeneratedAssembly *assembly, AssemblyObjectSection attributes) {
    for (int index = 0; index < assembly->object_sections.count; index++) {
        GeneratedObjectSection *section = LIST_AT(assembly->object_sections, GeneratedObjectSection, index);
        if (section->attributes.name_length == attributes.name_length &&
            memcmp(section->attributes.name, attributes.name, attributes.name_length) == 0) {
            if (attributes.explicit_alignment && section->attributes.alignment < attributes.alignment) {
                section->attributes.alignment = attributes.alignment;
            }
            return section;
        }
    }
    GeneratedObjectSection *section = arena_alloc(sizeof *section);
    attributes.name = arena_copy_text(attributes.name, attributes.name_length);
    section->attributes = attributes;
    section->index = assembly->object_sections.count + 1;
    list_push(&assembly->object_sections, section);
    return section;
}
#endif
