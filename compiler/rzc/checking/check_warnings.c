#include "checking/checking.h"

#include <string.h>

#include "common/diagnostics.h"

static bool path_matches_prefix(const char *path, const char *prefix) {
    if (path == NULL || prefix == NULL) {
        return false;
    }
    size_t len = strlen(prefix);
    if (strncmp(path, prefix, len) != 0) {
        return false;
    }
    return path[len] == '\0' || path[len] == '/' || path[len] == '.';
}

static void mark_import_for_path(Program *program, const char *source_path) {
    if (source_path == NULL) {
        return;
    }
    for (int i = 0; i < program->imports.count; i++) {
        Import *imp = LIST_AT(program->imports, Import, i);
        if (!imp->is_used && imp->resolved_prefix != NULL && path_matches_prefix(source_path, imp->resolved_prefix)) {
            imp->is_used = true;
        }
    }
}

static void mark_shape_imports(Program *program, const Shape *shape) {
    while (shape != NULL) {
        if (shape->structure != NULL) {
            mark_import_for_path(program, shape->structure->source_path);
        }
        if (shape->enumeration != NULL) {
            mark_import_for_path(program, shape->enumeration->source_path);
        }
        if (shape->kind == TYPE_FUNCTION) {
            for (int i = 0; i < shape->parameters.count; i++) {
                mark_shape_imports(program, LIST_AT(shape->parameters, Shape, i));
            }
            shape = shape->result;
            continue;
        }
        shape = shape->element;
    }
}

static bool has_asm_reference(const Statement *stmt, const char *name, const char *label) {
    if (stmt == NULL) {
        return false;
    }
    switch (stmt->kind) {
        case STATEMENT_ASM:
            return stmt->asm_text != NULL &&
                   ((name != NULL && strstr(stmt->asm_text, name) != NULL) ||
                    (label != NULL && strstr(stmt->asm_text, label) != NULL));
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                if (has_asm_reference(LIST_AT(stmt->block, Statement, i), name, label)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_IF:
            return has_asm_reference(stmt->if_statement.then_branch, name, label) ||
                   has_asm_reference(stmt->if_statement.else_branch, name, label);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return has_asm_reference(stmt->while_statement.body, name, label);
        case STATEMENT_FOR:
            return has_asm_reference(stmt->for_statement.body, name, label);
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                if (has_asm_reference(LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, name, label)) {
                    return true;
                }
            }
            return false;
        default:
            return false;
    }
}

static bool any_user_asm_mentions(const Program *program, const char *name, const char *label) {
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if (!fn->is_library && fn->body != NULL && has_asm_reference(fn->body, name, label)) {
            return true;
        }
    }
    return false;
}

static bool is_user_path(const char *path) {
    return path != NULL && strncmp(path, "<rzc>/", 6) != 0;
}

void check_program_warnings(Program *program, bool requires_main) {
    if (diagnostic_silent || program == NULL) {
        return;
    }
    const char *saved_path = diagnostic_source_path;

    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if (fn->is_library && (fn->is_referenced || fn->body_checked)) {
            mark_import_for_path(program, fn->source_path);
        }
        if (!fn->is_library) {
            mark_shape_imports(program, fn->return_shape);
            for (int p = 0; p < fn->parameters.count; p++) {
                mark_shape_imports(program, LIST_AT(fn->parameters, Parameter, p)->shape);
            }
            for (int l = 0; l < fn->locals.count; l++) {
                mark_shape_imports(program, LIST_AT(fn->locals, Symbol, l)->shape);
            }
        }
    }
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (g->is_library && g->symbol != NULL && g->symbol->is_used) {
            mark_import_for_path(program, g->source_path);
        }
        if (!g->is_library) {
            mark_shape_imports(program, g->shape);
        }
    }
    for (int i = 0; i < program->constants.count; i++) {
        const GlobalVariable *c = LIST_AT(program->constants, GlobalVariable, i);
        if (c->is_library && c->symbol != NULL && c->symbol->is_used) {
            mark_import_for_path(program, c->source_path);
        }
    }
    for (int i = 0; i < program->structs.count; i++) {
        const StructType *st = LIST_AT(program->structs, StructType, i);
        if (is_user_path(st->source_path)) {
            for (int f = 0; f < st->fields.count; f++) {
                mark_shape_imports(program, LIST_AT(st->fields, Field, f)->shape);
            }
        }
    }

    for (int i = 0; i < program->imports.count; i++) {
        Import *imp = LIST_AT(program->imports, Import, i);
        if (!is_user_path(imp->source_path) || imp->resolved_prefix == NULL || imp->is_used) {
            continue;
        }
        if ((strcmp(imp->name, "fmt") == 0 || strcmp(imp->name, "stdio") == 0) &&
            (program->uses_fmt || program->uses_stdio || program->native_stdio)) {
            continue;
        }
        if (strcmp(imp->name, "os") == 0 && program->uses_os_args) {
            continue;
        }
        if (strcmp(imp->name, "text") == 0 && program->native_text) {
            continue;
        }
        if (strcmp(imp->name, "program") == 0 || strcmp(imp->name, "testing") == 0) {
            continue;
        }
        diagnostic_source_path = imp->source_path;
        compile_warning(imp->line, imp->column,
                        "unused import '%s'; stripped all unused library code from compiled output (0 bytes kept)",
                        imp->name);
    }

    if (requires_main) {
        for (int i = 0; i < program->functions.count; i++) {
            const Function *fn = LIST_AT(program->functions, Function, i);
            if (fn->is_library || fn->is_exported || fn->is_referenced || fn->is_prototype || fn->body == NULL) {
                continue;
            }
            if (strcmp(fn->name, "main") == 0 || strcmp(fn->name, "DllMain") == 0 ||
                strncmp(fn->name, "__rz_", 5) == 0 || strncmp(fn->name, "test_", 5) == 0 ||
                fn->name[0] == '@' || fn->name[0] == '_') {
                continue;
            }
            if (any_user_asm_mentions(program, fn->name, NULL)) {
                continue;
            }
            diagnostic_source_path = fn->source_path;
            compile_warning(fn->line, fn->column,
                            "unused function '%s'; stripped from compiled output",
                            fn->name);
        }
        for (int i = 0; i < program->globals.count; i++) {
            const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
            if (g->is_library || g->is_exported || g->is_const || g->symbol == NULL || g->symbol->is_used) {
                continue;
            }
            if (g->name[0] == '@' || g->name[0] == '_') {
                continue;
            }
            if (any_user_asm_mentions(program, g->name, g->symbol->label)) {
                continue;
            }
            diagnostic_source_path = g->source_path;
            compile_warning(g->line, g->column,
                            "unused global variable '%s'; stripped from compiled output",
                            g->name);
        }
    }

    diagnostic_source_path = saved_path;
}
