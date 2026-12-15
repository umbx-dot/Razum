#include "checking/checking.h"

#include "checking/declaration_names.h"

const EnumType *find_enum(const Program *program, const char *name) {
    const DeclarationNames *names = program->declaration_names;
    return find_declaration(names == NULL ? NULL : &names->enums, &program->enums, offsetof(EnumType, name), name);
}
