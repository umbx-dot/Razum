#include "checking/checking.h"

#include "checking/declaration_names.h"

StructType *find_struct(const Program *program, const char *name) {
    const DeclarationNames *names = program->declaration_names;
    return find_declaration(names == NULL ? NULL : &names->structs, &program->structs, offsetof(StructType, name), name);
}
