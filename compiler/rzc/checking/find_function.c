#include "checking/checking.h"

#include "checking/declaration_names.h"

Function *find_function(const Program *program, const char *name) {
    const DeclarationNames *names = program->declaration_names;
    return find_declaration(names == NULL ? NULL : &names->functions, &program->functions, offsetof(Function, name), name);
}
