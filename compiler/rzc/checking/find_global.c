#include "checking/checking.h"

#include "checking/declaration_names.h"

GlobalVariable *find_global(const Program *program, const char *name) {
    const DeclarationNames *names = program->declaration_names;
    return find_declaration(names == NULL ? NULL : &names->globals, &program->globals, offsetof(GlobalVariable, name), name);
}
