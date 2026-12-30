#include "parsing/parsing.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/text_buffer.h"
#include "parsing/native_parser.h"

#ifndef RAZUM_NATIVE_FRONTEND
static Import *parse_import_path(TokenStream *stream, const Token *start, const char *source_path) {
    TextBuffer name = {0};
    if (stream_current(stream)->kind == TOKEN_STRING) {
        const Token *text_token = stream_advance(stream);
        if (text_token->string_length == 0) {
            compile_error(text_token->line, text_token->column, "an import path cannot be empty");
        }
        for (size_t i = 0; i < text_token->string_length; i++) {
            char ch = text_token->string_value[i];
            if (ch == '/') {
                ch = '.';
            }
            text_append_bytes(&name, &ch, 1);
        }
    } else {
        text_append(&name, stream_expect_name(stream, "a library or module name")->text);
        while (stream_accept_operator(stream, ".")) {
            text_append(&name, ".");
            text_append(&name, stream_expect_name(stream, "a folder name after '.'")->text);
        }
    }
    stream_end_statement(stream);
    Import *import = arena_alloc(sizeof *import);
    import->name = arena_copy_text(name.data, name.length);
    import->line = start->line;
    import->column = start->column;
    import->source_path = source_path;
    free(name.data);
    return import;
}

static void parse_import_group(TokenStream *stream, Program *program, const char *source_path) {
    stream_advance(stream);
    if (!stream_accept_operator(stream, "(")) {
        const Token *found = stream_current(stream);
        compile_error(found->line, found->column, "imports must use parentheses, as in import ( \"fmt\" )");
    }
    while (!stream_accept_operator(stream, ")")) {
        const Token *entry_start = stream_current(stream);
        arena_list_push(&program->imports, parse_import_path(stream, entry_start, source_path));
    }
    stream_accept_operator(stream, ";");
}

static Shape *clone_parameter_shape(const Shape *source) {
    Shape *copy = arena_alloc(sizeof *copy);
    *copy = *source;
    return copy;
}

static void parse_parameter_group(TokenStream *stream, PointerList *parameters, bool allow_sized, bool allow_untyped) {
    PointerList names = {0};
    do {
        arena_list_push(&names, (void *)stream_expect_name(stream, "a parameter name"));
    } while (stream_accept_operator(stream, ","));
    Shape *shape = NULL;
    if (allow_untyped && stream_is_operator(stream, ")", 0)) {
        const Token *first = LIST_AT(names, Token, 0);
        shape = new_shape(TYPE_UNKNOWN, first->line, first->column);
    } else {
        shape = parse_shape(stream);
        if (shape->kind == TYPE_ARRAY && shape->count > 0 && !allow_sized) {
            const Token *first = LIST_AT(names, Token, 0);
            compile_error(first->line, first->column, "write a slice parameter without its size, as in %s []%s; its .length comes with it",
                          first->text, describe_shape(shape->element));
        }
    }
    for (int index = 0; index < names.count; index++) {
        const Token *name = LIST_AT(names, Token, index);
        Parameter *parameter = arena_alloc(sizeof *parameter);
        parameter->name = name->text;
        parameter->shape = index == 0 ? shape : clone_parameter_shape(shape);
        parameter->type = parameter->shape->kind;
        parameter->line = name->line;
        parameter->column = name->column;
        arena_list_push(parameters, parameter);
    }
}

static bool statement_returns_value(const Statement *statement) {
    if (statement == NULL) {
        return false;
    }
    switch (statement->kind) {
        case STATEMENT_RETURN:
            return statement->return_value != NULL;
        case STATEMENT_BLOCK:
            for (int index = 0; index < statement->block.count; index++) {
                if (statement_returns_value(LIST_AT(statement->block, Statement, index))) {
                    return true;
                }
            }
            return false;
        case STATEMENT_IF:
            return statement_returns_value(statement->if_statement.then_branch) ||
                   statement_returns_value(statement->if_statement.else_branch);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return statement_returns_value(statement->while_statement.body);
        case STATEMENT_FOR:
            return statement_returns_value(statement->for_statement.body);
        case STATEMENT_SWITCH:
            for (int index = 0; index < statement->switch_statement.cases.count; index++) {
                if (statement_returns_value(LIST_AT(statement->switch_statement.cases, SwitchCase, index)->body)) {
                    return true;
                }
            }
            return false;
        default:
            return false;
    }
}

static bool is_contract_keyword(const Token *token) {
    return token->kind == TOKEN_NAME &&
           (strcmp(token->text, "requires") == 0 || strcmp(token->text, "ensures") == 0);
}

static void parse_contracts(TokenStream *stream, Function *function) {
    while (is_contract_keyword(stream_current(stream))) {
        bool is_ensures = strcmp(stream_current(stream)->text, "ensures") == 0;
        stream_advance(stream);
        bool braced = stream_accept_operator(stream, "{");
        bool saved = stream->no_struct_lit;
        if (!braced) {
            stream->no_struct_lit = true;
        }
        Expression *expr = parse_expression(stream);
        stream->no_struct_lit = saved;
        if (braced) {
            stream_expect_operator(stream, "}");
        }
        arena_list_push(is_ensures ? &function->ensures_clauses : &function->requires_clauses, expr);
    }
}

static Function *parse_function(TokenStream *stream, const Token *start, const char *extern_dll, bool is_exported) {
    Function *function = arena_alloc(sizeof *function);
    function->line = start->line;
    function->column = start->column;
    function->extern_dll = extern_dll;
    function->is_exported = is_exported;
    const char *receiver_struct = NULL;
    if (extern_dll == NULL && stream_accept_operator(stream, "(")) {
        const Token *recv_name = stream_expect_name(stream, "a receiver name");
        Shape *recv_shape = parse_shape(stream);
        stream_expect_operator(stream, ")");
        const Shape *base = recv_shape->kind == TYPE_POINTER ? recv_shape->element : recv_shape;
        if (base == NULL || base->kind != TYPE_STRUCT || base->struct_name == NULL) {
            compile_error(recv_shape->line, recv_shape->column, "a method receiver must be a struct or pointer to struct");
        }
        receiver_struct = base->struct_name;
        if (base->type_args.count > 0) {
            for (int ti = 0; ti < base->type_args.count; ti++) {
                const Shape *targ = LIST_AT(base->type_args, Shape, ti);
                if (targ->kind != TYPE_STRUCT || targ->type_args.count > 0 || targ->struct_name == NULL) {
                    compile_error(targ->line, targ->column, "a generic receiver requires type parameter names");
                }
                arena_list_push(&function->type_params, (void *)targ->struct_name);
            }
            function->is_generic = true;
        }
        Parameter *receiver = arena_alloc(sizeof *receiver);
        receiver->name = recv_name->text;
        receiver->shape = recv_shape;
        receiver->type = recv_shape->kind;
        receiver->line = recv_name->line;
        receiver->column = recv_name->column;
        arena_list_push(&function->parameters, receiver);
    }
    const Token *name = stream_expect_name(stream, "a function name");
    if (receiver_struct != NULL) {
        size_t size = strlen(receiver_struct) + strlen(name->text) + 3;
        char *mangled = arena_alloc(size);
        snprintf(mangled, size, "%s__%s", receiver_struct, name->text);
        function->name = mangled;
    } else {
        function->name = name->text;
    }
    if (extern_dll == NULL && stream_is_operator(stream, "[", 0)) {
        PointerList extra_tparams = parse_type_params(stream);
        for (int ti = 0; ti < extra_tparams.count; ti++) {
            arena_list_push(&function->type_params, extra_tparams.items[ti]);
        }
        function->is_generic = true;
    }
    stream_expect_operator(stream, "(");
    if (!stream_is_operator(stream, ")", 0)) {
        do {
            parse_parameter_group(stream, &function->parameters, extern_dll != NULL, extern_dll == NULL && !is_exported);
        } while (stream_accept_operator(stream, ","));
    }
    stream_expect_operator(stream, ")");
    for (int index = 0; index < function->parameters.count; index++) {
        if (LIST_AT(function->parameters, Parameter, index)->type == TYPE_UNKNOWN) {
            function->is_generic = true;
            break;
        }
    }
    bool has_return = !stream_at_statement_end(stream, 0) && !stream_is_operator(stream, "{", 0) &&
                      !is_contract_keyword(stream_current(stream));
    if (has_return && stream_accept_operator(stream, "(")) {
        function->return_shape = parse_shape(stream);
        function->return_type = function->return_shape->kind;
        function->result = RESULT_EXPLICIT;
        while (stream_accept_operator(stream, ",")) {
            Shape *extra = parse_shape(stream);
            Shape *pointer = new_shape(TYPE_POINTER, extra->line, extra->column);
            pointer->element = extra;
            char name_buf[32];
            snprintf(name_buf, sizeof name_buf, "@ret_%d", function->extra_returns + 1);
            Parameter *out_param = arena_alloc(sizeof *out_param);
            out_param->name = arena_copy_text(name_buf, strlen(name_buf));
            out_param->shape = pointer;
            out_param->type = TYPE_POINTER;
            out_param->line = extra->line;
            out_param->column = extra->column;
            arena_list_push(&function->parameters, out_param);
            function->extra_returns++;
        }
        stream_expect_operator(stream, ")");
    } else if (has_return) {
        function->return_shape = parse_shape(stream);
        function->return_type = function->return_shape->kind;
        function->result = RESULT_EXPLICIT;
    } else if (extern_dll != NULL || is_exported ||
               (!stream_is_operator(stream, "{", 0) && !is_contract_keyword(stream_current(stream)))) {
        function->return_shape = new_shape(TYPE_VOID, start->line, start->column);
        function->return_type = TYPE_VOID;
        function->result = RESULT_EXPLICIT;
    } else if (strcmp(name->text, "main") == 0) {
        function->return_shape = new_shape(TYPE_INT, start->line, start->column);
        function->return_type = TYPE_INT;
        function->result = RESULT_MAIN;
    } else {
        function->return_shape = new_shape(TYPE_VOID, start->line, start->column);
        function->return_type = TYPE_VOID;
        function->result = RESULT_EXPLICIT;
    }
    if (extern_dll == NULL) {
        parse_contracts(stream, function);
    }
    if (extern_dll != NULL) {
        stream_end_statement(stream);
    } else if (stream_is_operator(stream, "{", 0)) {
        function->body = parse_block(stream);
        function->end_line = stream_peek(stream, -1)->line;
        if (!has_return && !is_exported && function->result != RESULT_MAIN && statement_returns_value(function->body)) {
            function->return_shape->kind = TYPE_UNKNOWN;
            function->return_type = TYPE_UNKNOWN;
            function->result = RESULT_PENDING;
        }
    } else {
        stream_end_statement(stream);
        function->is_prototype = true;
    }
    return function;
}

static bool ends_with_dll(const char *text, size_t length) {
    static const char SUFFIX[] = ".dll";
    if (length <= 4) {
        return false;
    }
    for (size_t index = 0; index < 4; index++) {
        char character = text[length - 4 + index];
        char lower = character >= 'A' && character <= 'Z' ? (char)(character - 'A' + 'a') : character;
        if (lower != SUFFIX[index]) {
            return false;
        }
    }
    return true;
}

static const char *parse_dll_name(TokenStream *stream) {
    const Token *token = stream_current(stream);
    if (token->kind != TOKEN_STRING || token->string_length == 0) {
        compile_error(token->line, token->column, "extern needs a DLL name in quotes, as in extern \"user32\" func MessageBoxA(...) i32");
    }
    stream_advance(stream);
    size_t length = token->string_length;
    if (ends_with_dll(token->string_value, length)) {
        length -= 4;
    }
    char *dll = arena_copy_text(token->string_value, length);
    for (char *cursor = dll; *cursor != '\0'; cursor++) {
        char character = *cursor;
        bool allowed = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                       (character >= '0' && character <= '9') || character == '_';
        if (!allowed) {
            compile_error(token->line, token->column, "a DLL name may only hold letters, digits and _, as in \"ws2_32\"");
        }
        if (character >= 'A' && character <= 'Z') {
            *cursor = (char)(character - 'A' + 'a');
        }
    }
    return dll;
}

static GlobalVariable *parse_global(TokenStream *stream, const Token *start, bool is_const, bool is_exported) {
    const Token *name = stream_expect_name(stream, is_const ? "a constant name" : "a global variable name");
    GlobalVariable *variable = arena_alloc(sizeof *variable);
    variable->name = name->text;
    variable->line = start->line;
    variable->column = start->column;
    variable->is_const = is_const;
    variable->is_exported = is_exported;
    if (stream_is_operator(stream, "=", 0)) {
        variable->shape = new_shape(TYPE_UNKNOWN, start->line, start->column);
    } else {
        variable->shape = parse_shape(stream);
    }
    variable->type = variable->shape->kind;
    if (stream_accept_operator(stream, "=")) {
        variable->initial = parse_initializer(stream);
    }
    if (is_const && variable->initial == NULL) {
        compile_error(start->line, start->column, "const '%s' needs a value, as in const %s = 10", name->text, name->text);
    }
    stream_end_statement(stream);
    return variable;
}

typedef struct {
    TokenStream *stream;
    Program *program;
    const char *source_path;
    const char *source_text;
    bool is_library;
} ItemContext;

static void parse_item(void *data) {
    ItemContext *context = data;
    TokenStream *stream = context->stream;
    Program *program = context->program;
    const char *source_path = context->source_path;
    const char *source_text = context->source_text;
    bool is_library = context->is_library;
    const Token *start = stream_current(stream);
    bool declares_program = start->kind == TOKEN_NAME && strcmp(start->text, "program") == 0 &&
                            stream_peek(stream, 1)->kind == TOKEN_NAME &&
                            (stream_is_operator(stream, ";", 2) ||
                             (stream_at_statement_end(stream, 2) &&
                              (strcmp(stream_peek(stream, 1)->text, "gui") == 0 ||
                               strcmp(stream_peek(stream, 1)->text, "console") == 0)));
    if (declares_program) {
        const Token *kind = stream_peek(stream, 1);
        if (strcmp(kind->text, "gui") != 0 && strcmp(kind->text, "console") != 0) {
            compile_error(kind->line, kind->column, "a program is 'gui' (a window, no console) or 'console', as in program gui");
        }
        program->is_window_program = strcmp(kind->text, "gui") == 0;
        stream_advance(stream);
        stream_advance(stream);
        stream_end_statement(stream);
    } else if (stream_is_keyword(stream, "import")) {
        parse_import_group(stream, program, source_path);
    } else if (start->kind == TOKEN_NAME && strcmp(start->text, "type") == 0) {
        stream_advance(stream);
        const Token *name = stream_expect_name(stream, "a type name");
        PointerList type_params = {0};
        if (stream_is_operator(stream, "[", 0)) {
            type_params = parse_type_params(stream);
        }
        if (stream_accept_keyword(stream, "struct")) {
            StructType *structure = parse_struct(stream, start, name);
            structure->source_path = source_path;
            structure->is_library = is_library;
            structure->type_params = type_params;
            structure->is_generic = type_params.count > 0;
            arena_list_push(&program->structs, structure);
        } else if (stream_current(stream)->kind == TOKEN_NAME && strcmp(stream_current(stream)->text, "interface") == 0) {
            if (type_params.count > 0) {
                compile_error(start->line, start->column, "interface '%s' cannot have type parameters", name->text);
            }
            stream_advance(stream);
            InterfaceType *iface = parse_interface(stream, start, name);
            iface->source_path = source_path;
            iface->is_library = is_library;
            arena_list_push(&program->interfaces, iface);
        } else if (stream_accept_keyword(stream, "enum")) {
            EnumType *enumeration = parse_enum(stream, start, name);
            enumeration->source_path = source_path;
            enumeration->type_params = type_params;
            enumeration->is_generic = type_params.count > 0;
            if (enumeration->is_generic) {
                enumeration->is_tagged = true;
            }
            arena_list_push(enumeration->is_tagged ? &program->tagged_enums : &program->enums, enumeration);
        } else {
            const Token *found = stream_current(stream);
            compile_error(found->line, found->column, "expected 'struct', 'interface', or 'enum' after 'type %s', found %s",
                          name->text, describe_token(found));
        }
    } else if (stream_accept_keyword(stream, "const")) {
        GlobalVariable *variable = parse_global(stream, start, true, false);
        variable->source_path = source_path;
        variable->is_library = is_library;
        arena_list_push(&program->globals, variable);
    } else if (stream_accept_keyword(stream, "var")) {
        GlobalVariable *variable = parse_global(stream, start, false, false);
        variable->source_path = source_path;
        variable->is_library = is_library;
        arena_list_push(&program->globals, variable);
    } else if (stream_accept_keyword(stream, "extern")) {
        const char *dll = parse_dll_name(stream);
        if (!stream_accept_keyword(stream, "func")) {
            const Token *found = stream_current(stream);
            compile_error(found->line, found->column, "expected 'func' after extern \"%s\", found %s", dll, describe_token(found));
        }
        Function *function = parse_function(stream, start, dll, false);
        function->source_path = source_path;
        function->source_text = source_text;
        function->is_library = is_library;
        arena_list_push(&program->functions, function);
    } else if (stream_accept_keyword(stream, "export")) {
        if (stream_accept_keyword(stream, "func")) {
            Function *function = parse_function(stream, start, NULL, true);
            function->source_path = source_path;
            function->source_text = source_text;
            function->is_library = is_library;
            arena_list_push(&program->functions, function);
        } else if (stream_accept_keyword(stream, "var")) {
            GlobalVariable *variable = parse_global(stream, start, false, true);
            variable->source_path = source_path;
            variable->is_library = is_library;
            arena_list_push(&program->globals, variable);
        } else {
            const Token *found = stream_current(stream);
            compile_error(found->line, found->column, "expected 'func' or 'var' after 'export', found %s", describe_token(found));
        }
    } else if (stream_accept_keyword(stream, "func")) {
        Function *function = parse_function(stream, start, NULL, false);
        function->source_path = source_path;
        function->source_text = source_text;
        function->is_library = is_library;
        arena_list_push(&program->functions, function);
    } else if (start->kind == TOKEN_ASM) {
        compile_error(start->line, start->column, "asm blocks belong inside a function");
    } else {
        compile_error(start->line, start->column, "expected 'import', 'type', 'const', 'var', 'func', 'extern' or 'export', found %s",
                      describe_token(start));
    }
}
#endif

static bool is_operator(const Token *token, char text) {
    return token->kind == TOKEN_OPERATOR && token->text[0] == text && token->text[1] == '\0';
}

static bool skip_balanced_item(TokenStream *stream, int item_start) {
    int depth = 0;
    for (int index = item_start; index < stream->tokens.count; index++) {
        const Token *token = &stream->tokens.items[index];
        if (token->kind == TOKEN_END) {
            return false;
        }
        if (is_operator(token, '{')) {
            depth++;
        } else if (is_operator(token, '}')) {
            depth--;
            if (depth == 0) {
                stream->index = index + 1;
                return true;
            }
        } else if (depth == 0 && is_operator(token, ';') && index >= stream->index) {
            stream->index = index + 1;
            return true;
        }
    }
    return false;
}

static void skip_to_next_item(TokenStream *stream, int item_start) {
    if (skip_balanced_item(stream, item_start) && stream->index > item_start) {
        return;
    }
    stream_advance(stream);
    while (stream_current(stream)->kind != TOKEN_END) {
        const Token *token = stream_current(stream);
        bool starts_line_at_margin = token->column == 1 && !is_operator(token, '}');
        if (starts_line_at_margin) {
            return;
        }
        stream_advance(stream);
    }
}

void parse_file(TokenArray tokens, Program *program, const char *source_path, const char *source_text, bool is_library) {
    TokenStream stream = {tokens, 0, false};
#ifdef RAZUM_NATIVE_FRONTEND
    static ParseNode *shared_nodes = NULL;
    static int shared_capacity = 0;
    if (shared_nodes == NULL) {
        shared_capacity = 4096;
        shared_nodes = malloc((size_t)shared_capacity * sizeof *shared_nodes);
        if (shared_nodes == NULL) {
            fatal_error("out of memory");
        }
    }
#endif
    ItemContext context = {
        .stream = &stream, .program = program, .source_path = source_path, .source_text = source_text,
        .is_library = is_library,
#ifdef RAZUM_NATIVE_FRONTEND
        .nodes = shared_nodes, .initial_nodes = NULL, .capacity = shared_capacity,
#endif
    };
    while (stream_current(&stream)->kind != TOKEN_END) {
        int item_start = stream.index;
#ifdef RAZUM_NATIVE_FRONTEND
        if (!diagnostic_try(parse_native_item, &context)) {
#else
        if (!diagnostic_try(parse_item, &context)) {
#endif
            skip_to_next_item(&stream, item_start);
        }
    }
#ifdef RAZUM_NATIVE_FRONTEND
    shared_nodes = context.nodes;
    shared_capacity = context.capacity;
#endif
}
