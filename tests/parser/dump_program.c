#include "dump_syntax.h"

#include <inttypes.h>
#include <string.h>

void dump_bytes(const char *text, size_t length) {
    printf(" %zu:", length);
    for (size_t i = 0; i < length; i++) {
        printf("%02x", (unsigned)(unsigned char)text[i]);
    }
}

void dump_string(const char *text) {
    if (text == NULL) {
        printf(" -");
    } else {
        dump_bytes(text, strlen(text));
    }
}

static void dump_record(const StructType *record) {
    printf("struct@%d:%d", record->line, record->column);
    dump_string(record->name);
    for (int i = 0; i < record->fields.count; i++) {
        const Field *field = LIST_AT(record->fields, Field, i);
        printf(" (field@%d:%d", field->line, field->column);
        dump_string(field->name);
        dump_shape(field->shape);
        printf(")");
    }
    printf("\n");
}

static void dump_enum(const EnumType *type) {
    printf("enum@%d:%d", type->line, type->column);
    dump_string(type->name);
    for (int i = 0; i < type->members.count; i++) {
        const EnumMember *member = LIST_AT(type->members, EnumMember, i);
        printf(" (member@%d:%d %" PRId64, member->line, member->column, member->value);
        dump_string(member->name);
        printf(")");
    }
    printf("\n");
}

static void dump_function(const Function *function) {
    printf("function@%d:%d %d %d %d %d %d %d", function->line, function->column, function->end_line, function->return_type,
           function->result, function->checked_memory, function->is_prototype, function->borrow_source);
    printf(" %d", function->is_exported);
    dump_string(function->name);
    dump_string(function->extern_dll);
    dump_shape(function->return_shape);
    for (int i = 0; i < function->parameters.count; i++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, i);
        printf(" (parameter@%d:%d %d", parameter->line, parameter->column, parameter->type);
        dump_string(parameter->name);
        dump_shape(parameter->shape);
        printf(")");
    }
    dump_statement(function->body);
    printf("\n");
}

void dump_program(const Program *program) {
    printf("program %d\n", program->is_window_program);
    for (int i = 0; i < program->imports.count; i++) {
        const Import *import = LIST_AT(program->imports, Import, i);
        printf("import@%d:%d", import->line, import->column);
        dump_string(import->name);
        printf("\n");
    }
    for (int i = 0; i < program->structs.count; i++) {
        dump_record(LIST_AT(program->structs, StructType, i));
    }
    for (int i = 0; i < program->enums.count; i++) {
        dump_enum(LIST_AT(program->enums, EnumType, i));
    }
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, i);
        printf("global@%d:%d %d %d %d", variable->line, variable->column, variable->type,
               variable->is_exported, variable->is_const);
        dump_string(variable->name);
        dump_shape(variable->shape);
        dump_expression(variable->initial);
        printf("\n");
    }
    for (int i = 0; i < program->functions.count; i++) {
        dump_function(LIST_AT(program->functions, Function, i));
    }
}
