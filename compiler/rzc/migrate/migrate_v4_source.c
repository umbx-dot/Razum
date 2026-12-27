#include "migrate/migrate.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "lexing/lexing.h"
#include "migrate/v3/v3_parse.h"
#include "parsing/parsing.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

#ifndef RAZUM_NATIVE_FRONTEND
typedef enum {
    V4_ITEM_STRUCT,
    V4_ITEM_ENUM,
    V4_ITEM_GLOBAL,
    V4_ITEM_FUNCTION,
} V4ItemKind;

typedef struct {
    V4ItemKind kind;
    int line;
    int column;
    const void *pointer;
} V4Item;

static int compare_v4_items(const void *left, const void *right) {
    const V4Item *a = left;
    const V4Item *b = right;
    if (a->line != b->line) {
        return a->line < b->line ? -1 : 1;
    }
    if (a->column != b->column) {
        return a->column < b->column ? -1 : 1;
    }
    return 0;
}

static void emit_v4_struct(TextBuffer *out, const StructType *structure) {
    text_append(out, "type ");
    text_append(out, structure->name);
    text_append(out, " struct {\n");
    for (int i = 0; i < structure->fields.count; i++) {
        const Field *field = LIST_AT(structure->fields, Field, i);
        emit_v4_indent(out, 1);
        text_append(out, field->name);
        text_append(out, " ");
        emit_v4_shape(out, field->shape);
        text_append(out, "\n");
    }
    text_append(out, "}\n");
}

static void emit_v4_enum(TextBuffer *out, const EnumType *enumeration) {
    text_append(out, "type ");
    text_append(out, enumeration->name);
    text_append(out, " enum {\n");
    int64_t expected = 0;
    for (int i = 0; i < enumeration->members.count; i++) {
        const EnumMember *member = LIST_AT(enumeration->members, EnumMember, i);
        emit_v4_indent(out, 1);
        text_append(out, member->name);
        if (member->value != expected) {
            char number[32];
            snprintf(number, sizeof number, " = %" PRId64, member->value);
            text_append(out, number);
        }
        text_append(out, "\n");
        expected = member->value + 1;
    }
    text_append(out, "}\n");
}

static void emit_v4_global(TextBuffer *out, const GlobalVariable *global) {
    if (global->is_exported) {
        text_append(out, "export ");
    }
    text_append(out, global->is_const ? "const " : "var ");
    text_append(out, global->name);
    text_append(out, " ");
    emit_v4_shape(out, global->shape);
    if (global->initial != NULL) {
        text_append(out, " = ");
        emit_v4_initializer(out, global->initial, global->shape, false);
    }
    text_append(out, "\n");
}

static void emit_v4_function(TextBuffer *out, const Function *function) {
    if (function->extern_dll != NULL) {
        text_append(out, "extern \"");
        text_append(out, function->extern_dll);
        text_append(out, "\" ");
    } else if (function->is_exported) {
        text_append(out, "export ");
    }
    text_append(out, "func ");
    text_append(out, function->name);
    text_append(out, "(");
    for (int i = 0; i < function->parameters.count; i++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, i);
        if (i > 0) {
            text_append(out, ", ");
        }
        text_append(out, parameter->name);
        text_append(out, " ");
        emit_v4_shape(out, parameter->shape);
    }
    text_append(out, ")");
    bool has_return = function->result != RESULT_PENDING && function->result != RESULT_MAIN &&
                      function->return_shape != NULL && function->return_shape->kind != TYPE_VOID;
    if (has_return) {
        text_append(out, " ");
        emit_v4_shape(out, function->return_shape);
    }
    if (function->extern_dll != NULL || function->is_prototype || function->body == NULL) {
        text_append(out, "\n");
        return;
    }
    text_append(out, " {\n");
    emit_v4_block_body(out, function->body, 1);
    text_append(out, "}\n");
}

static bool needs_blank_between(const V4Item *previous, const V4Item *current) {
    if (previous->kind == V4_ITEM_GLOBAL && current->kind == V4_ITEM_GLOBAL) {
        const GlobalVariable *a = previous->pointer;
        const GlobalVariable *b = current->pointer;
        return a->is_const != b->is_const;
    }
    return true;
}
#endif

typedef struct {
    const char *path;
    const char *text;
    size_t length;
    Program *program;
} MigrateParseWork;

static void parse_v3_work(void *data) {
    MigrateParseWork *work = data;
    TokenArray tokens = v3_tokenize(work->text, work->length);
    v3_parse_file(tokens, work->program, work->path, work->text, false);
}

static void parse_v4_work(void *data) {
    MigrateParseWork *work = data;
    TokenArray tokens = tokenize(work->text, work->length);
    parse_file(tokens, work->program, work->path, work->text, false);
}

char *migrate_v4_source(const char *source_path, const char *text, size_t length) {
    diagnostic_source_path = source_path;
    register_diagnostic_source(source_path, text);

#ifdef RAZUM_NATIVE_FRONTEND
    int32_t tok_cap = (int32_t)(length * 2 + 256);
    int32_t node_cap = (int32_t)(length * 4 + 512);
    size_t out_cap = length * 2 + 1024;
    V3Token *toks = malloc((size_t)tok_cap * sizeof *toks);
    V3Node *nodes = malloc((size_t)node_cap * sizeof *nodes);
    char *out = malloc(out_cap);
    if (toks != NULL && nodes != NULL && out != NULL) {
        int64_t written = rzc_migrate_v4_source((uint8_t *)text, (int64_t)length, toks, tok_cap, nodes, node_cap, (uint8_t *)out, (int64_t)out_cap);
        if (written >= (int64_t)out_cap) {
            out_cap = (size_t)written + 1;
            char *grown = realloc(out, out_cap);
            if (grown != NULL) {
                out = grown;
                written = rzc_migrate_v4_source((uint8_t *)text, (int64_t)length, toks, tok_cap, nodes, node_cap, (uint8_t *)out, (int64_t)out_cap);
            } else {
                written = -1;
            }
        }
        free(toks);
        free(nodes);
        if (written >= 0) {
            return out;
        }
        free(out);
    } else {
        free(toks);
        free(nodes);
        free(out);
    }
    diagnostic_silent = true;
    diagnostic_count = 0;
    Program v4_program = {0};
    MigrateParseWork v4_work = {source_path, text, length, &v4_program};
    bool v4_ok = diagnostic_try(parse_v4_work, &v4_work) && diagnostic_count == 0;
    diagnostic_silent = false;
    if (v4_ok) {
        TextBuffer copy = {0};
        text_append_bytes(&copy, text, length);
        return copy.data != NULL ? copy.data : calloc(1, 1);
    }
    diagnostic_count = 0;
    Program err_program = {0};
    MigrateParseWork err_work = {source_path, text, length, &err_program};
    diagnostic_try(parse_v3_work, &err_work);
    return NULL;
#else
    diagnostic_silent = true;
    diagnostic_count = 0;
    Program program = {0};
    MigrateParseWork v3_work = {source_path, text, length, &program};
    bool v3_ok = diagnostic_try(parse_v3_work, &v3_work) && diagnostic_count == 0;
    if (!v3_ok) {
        diagnostic_count = 0;
        Program v4_program = {0};
        MigrateParseWork v4_work = {source_path, text, length, &v4_program};
        bool v4_ok = diagnostic_try(parse_v4_work, &v4_work) && diagnostic_count == 0;
        diagnostic_silent = false;
        if (v4_ok) {
            TextBuffer copy = {0};
            text_append_bytes(&copy, text, length);
            return copy.data != NULL ? copy.data : calloc(1, 1);
        }
        diagnostic_count = 0;
        Program err_program = {0};
        MigrateParseWork err_work = {source_path, text, length, &err_program};
        diagnostic_try(parse_v3_work, &err_work);
        return NULL;
    }
    diagnostic_silent = false;
    TextBuffer out = {0};
    bool emitted = false;
    if (program.is_window_program) {
        text_append(&out, "program gui\n");
        emitted = true;
    }
    if (program.imports.count > 0) {
        if (emitted) {
            text_append(&out, "\n");
        }
        text_append(&out, "import (\n");
        for (int i = 0; i < program.imports.count; i++) {
            emit_v4_indent(&out, 1);
            text_append(&out, LIST_AT(program.imports, Import, i)->name);
            text_append(&out, "\n");
        }
        text_append(&out, ")\n");
        emitted = true;
    }
    int total = program.structs.count + program.enums.count + program.globals.count + program.functions.count;
    V4Item *items = total > 0 ? arena_alloc((size_t)total * sizeof *items) : NULL;
    int count = 0;
    for (int i = 0; i < program.structs.count; i++) {
        const StructType *item = LIST_AT(program.structs, StructType, i);
        items[count++] = (V4Item){V4_ITEM_STRUCT, item->line, item->column, item};
    }
    for (int i = 0; i < program.enums.count; i++) {
        const EnumType *item = LIST_AT(program.enums, EnumType, i);
        items[count++] = (V4Item){V4_ITEM_ENUM, item->line, item->column, item};
    }
    for (int i = 0; i < program.globals.count; i++) {
        const GlobalVariable *item = LIST_AT(program.globals, GlobalVariable, i);
        items[count++] = (V4Item){V4_ITEM_GLOBAL, item->line, item->column, item};
    }
    for (int i = 0; i < program.functions.count; i++) {
        const Function *item = LIST_AT(program.functions, Function, i);
        items[count++] = (V4Item){V4_ITEM_FUNCTION, item->line, item->column, item};
    }
    if (count > 1) {
        qsort(items, (size_t)count, sizeof *items, compare_v4_items);
    }
    for (int i = 0; i < count; i++) {
        if (emitted && (i == 0 || needs_blank_between(&items[i - 1], &items[i]))) {
            text_append(&out, "\n");
        }
        switch (items[i].kind) {
            case V4_ITEM_STRUCT:
                emit_v4_struct(&out, items[i].pointer);
                break;
            case V4_ITEM_ENUM:
                emit_v4_enum(&out, items[i].pointer);
                break;
            case V4_ITEM_GLOBAL:
                emit_v4_global(&out, items[i].pointer);
                break;
            case V4_ITEM_FUNCTION:
                emit_v4_function(&out, items[i].pointer);
                break;
        }
        emitted = true;
    }
    if (out.data == NULL) {
        text_append(&out, "");
    }
    return out.data;
#endif
}
