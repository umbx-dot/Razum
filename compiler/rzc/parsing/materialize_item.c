#include "parsing/native_parser.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include <stdio.h>
#include <string.h>

#include "common/arena.h"

char *copy_dll_name(const char *text, size_t length) {
    char *dll = arena_copy_text(text, length);
    for (char *letter = dll; *letter != '\0'; letter++) {
        if (*letter >= 'A' && *letter <= 'Z') {
            *letter = (char)(*letter - 'A' + 'a');
        }
    }
    return dll;
}

static const char *node_name(const ParseNode *node) {
    const Token *token = (const Token *)node->token;
    return token->text;
}

static Import *materialize_import(ItemContext *context, const ParseNode *node) {
    const ParseNode *nodes = context->nodes;
    char *text = NULL;
    if (node->first != 0 && nodes[node->first].kind == EXPRESSION_STRING) {
        const Token *token = (const Token *)nodes[node->first].token;
        text = arena_copy_text(token->string_value, token->string_length);
        for (size_t i = 0; i < token->string_length; i++) {
            if (text[i] == '/') {
                text[i] = '.';
            }
        }
    } else {
        size_t length = 0;
        for (int id = node->first; id != 0; id = nodes[id].next) {
            length += strlen(node_name(&nodes[id])) + (nodes[id].next != 0 ? 1u : 0u);
        }
        text = arena_alloc(length + 1);
        char *cursor = text;
        for (int id = node->first; id != 0; id = nodes[id].next) {
            const char *name = node_name(&nodes[id]);
            size_t size = strlen(name);
            memcpy(cursor, name, size);
            cursor += size;
            if (nodes[id].next != 0) {
                *cursor++ = '.';
            }
        }
        *cursor = '\0';
    }
    Import *import = arena_alloc(sizeof *import);
    import->name = text;
    import->line = node->line;
    import->column = node->column;
    import->source_path = context->source_path;
    return import;
}

static StructType *materialize_record(ItemContext *context, const ParseNode *node) {
    StructType *record = arena_alloc(sizeof *record);
    record->name = node_name(node);
    record->line = node->line;
    record->column = node->column;
    record->source_path = context->source_path;
    record->is_library = context->is_library;
    const ParseNode *nodes = context->nodes;
    for (int id = node->third; id != 0; id = nodes[id].next) {
        arena_list_push(&record->type_params, (void *)node_name(&nodes[id]));
    }
    record->is_generic = record->type_params.count > 0;
    for (int id = node->first; id != 0; id = nodes[id].next) {
        const ParseNode *child = &nodes[id];
        Field *field = arena_alloc(sizeof *field);
        field->name = node_name(child);
        field->shape = materialize_shape(nodes, child->first);
        field->line = child->line;
        field->column = child->column;
        arena_list_push(&record->fields, field);
    }
    return record;
}

static InterfaceType *materialize_interface(ItemContext *context, const ParseNode *node) {
    InterfaceType *iface = arena_alloc(sizeof *iface);
    iface->name = node_name(node);
    iface->line = node->line;
    iface->column = node->column;
    iface->source_path = context->source_path;
    iface->is_library = context->is_library;
    const ParseNode *nodes = context->nodes;
    for (int id = node->second; id != 0; id = nodes[id].next) {
        arena_list_push(&iface->embeds, (void *)node_name(&nodes[id]));
    }
    for (int id = node->first; id != 0; id = nodes[id].next) {
        const ParseNode *mnode = &nodes[id];
        InterfaceMethod *method = arena_alloc(sizeof *method);
        method->name = node_name(mnode);
        method->line = mnode->line;
        method->column = mnode->column;
        method->return_shape = materialize_shape(nodes, mnode->first);
        for (int pid = mnode->second; pid != 0; pid = nodes[pid].next) {
            const ParseNode *pnode = &nodes[pid];
            Parameter *param = arena_alloc(sizeof *param);
            param->name = node_name(pnode);
            param->shape = materialize_shape(nodes, pnode->first);
            param->type = param->shape->kind;
            param->line = pnode->line;
            param->column = pnode->column;
            arena_list_push(&method->parameters, param);
        }
        for (int rid = mnode->third; rid != 0; rid = nodes[rid].next) {
            arena_list_push(&method->extra_return_shapes, materialize_shape(nodes, nodes[rid].first));
        }
        arena_list_push(&iface->methods, method);
    }
    return iface;
}

static EnumType *materialize_enum(ItemContext *context, const ParseNode *node) {
    EnumType *enumeration = arena_alloc(sizeof *enumeration);
    enumeration->name = node_name(node);
    enumeration->line = node->line;
    enumeration->column = node->column;
    enumeration->source_path = context->source_path;
    enumeration->is_tagged = node->flags != 0;
    const ParseNode *nodes = context->nodes;
    for (int id = node->third; id != 0; id = nodes[id].next) {
        arena_list_push(&enumeration->type_params, (void *)node_name(&nodes[id]));
    }
    enumeration->is_generic = enumeration->type_params.count > 0;
    if (enumeration->is_generic) {
        enumeration->is_tagged = true;
    }
    for (int id = node->first; id != 0; id = nodes[id].next) {
        const ParseNode *child = &nodes[id];
        EnumMember *member = arena_alloc(sizeof *member);
        member->name = node_name(child);
        member->value = (int64_t)child->value;
        member->line = child->line;
        member->column = child->column;
        for (int pid = child->first; pid != 0; pid = nodes[pid].next) {
            arena_list_push(&member->payload_shapes, materialize_shape(nodes, pid));
        }
        arena_list_push(&enumeration->members, member);
    }
    return enumeration;
}

static GlobalVariable *materialize_global(ItemContext *context, const ParseNode *node) {
    enum { ITEM_EXPORT = 1, ITEM_CONST = 8 };
    GlobalVariable *variable = arena_alloc(sizeof *variable);
    variable->shape = materialize_shape(context->nodes, node->first);
    variable->type = variable->shape->kind;
    variable->name = node_name(node);
    variable->line = node->line;
    variable->column = node->column;
    variable->initial = materialize_expression(context->nodes, node->second);
    variable->is_exported = (node->flags & ITEM_EXPORT) != 0;
    variable->is_const = (node->flags & ITEM_CONST) != 0;
    variable->is_library = context->is_library;
    variable->source_path = context->source_path;
    return variable;
}

static Function *materialize_function(ItemContext *context, const ParseNode *node) {
    enum { ITEM_EXPORT = 1, ITEM_CHECKED = 2, ITEM_PROTOTYPE = 4, ITEM_METHOD = 16 };
    Function *function = arena_alloc(sizeof *function);
    const ParseNode *nodes = context->nodes;
    function->return_shape = materialize_shape(nodes, node->first);
    function->return_type = function->return_shape->kind;
    if ((node->flags & ITEM_METHOD) != 0) {
        const Token *receiver = (const Token *)node->alternate;
        const char *method_name = node_name(node);
        size_t size = strlen(receiver->text) + strlen(method_name) + 3;
        char *mangled = arena_alloc(size);
        snprintf(mangled, size, "%s__%s", receiver->text, method_name);
        function->name = mangled;
    } else {
        function->name = node_name(node);
    }
    function->line = node->line;
    function->column = node->column;
    for (int id = node->second; id != 0; id = nodes[id].next) {
        const ParseNode *child = &nodes[id];
        if (child->kind == 60) {
            arena_list_push(&function->type_params, (void *)node_name(child));
            function->is_generic = true;
            continue;
        }
        if (child->kind == 59) {
            Expression *clause = materialize_expression(nodes, child->first);
            arena_list_push(child->flags != 0 ? &function->ensures_clauses : &function->requires_clauses, clause);
            continue;
        }
        Parameter *parameter = arena_alloc(sizeof *parameter);
        if (child->token != NULL) {
            parameter->name = node_name(child);
            parameter->shape = materialize_shape(nodes, child->first);
            parameter->type = parameter->shape->kind;
            if (parameter->type == TYPE_UNKNOWN) {
                function->is_generic = true;
            }
        } else {
            char name_buf[32];
            snprintf(name_buf, sizeof name_buf, "@ret_%d", function->extra_returns + 1);
            parameter->name = arena_copy_text(name_buf, strlen(name_buf));
            Shape *pointer = new_shape(TYPE_POINTER, child->line, child->column);
            pointer->element = materialize_shape(nodes, child->first);
            parameter->shape = pointer;
            parameter->type = TYPE_POINTER;
            function->extra_returns++;
        }
        parameter->line = child->line;
        parameter->column = child->column;
        arena_list_push(&function->parameters, parameter);
    }
    function->body = materialize_statement(nodes, node->third);
    function->borrow_source = node->fourth;
    function->result = (FunctionResult)node->detail;
    function->is_exported = (node->flags & ITEM_EXPORT) != 0;
    function->checked_memory = (node->flags & ITEM_CHECKED) != 0;
    function->is_prototype = (node->flags & ITEM_PROTOTYPE) != 0;
    function->source_path = context->source_path;
    function->source_text = context->source_text;
    function->is_library = context->is_library;
    const Token *dll = (node->flags & ITEM_METHOD) != 0 ? NULL : (const Token *)node->alternate;
    if (dll != NULL) {
        function->extern_dll = copy_dll_name(dll->string_value, (size_t)node->value);
    } else {
        function->end_line = (int)node->value;
    }
    return function;
}

void materialize_item(ItemContext *context, int index) {
    const ParseNode *node = &context->nodes[index];
    Program *program = context->program;
    switch (node->kind) {
        case PARSED_PROGRAM: program->is_window_program = node->flags != 0; break;
        case PARSED_IMPORT:
            for (int id = index; id != 0; id = context->nodes[id].next) {
                arena_list_push(&program->imports, materialize_import(context, &context->nodes[id]));
            }
            break;
        case PARSED_RECORD: arena_list_push(&program->structs, materialize_record(context, node)); break;
        case PARSED_INTERFACE: arena_list_push(&program->interfaces, materialize_interface(context, node)); break;
        case PARSED_ENUM: {
            EnumType *en = materialize_enum(context, node);
            arena_list_push(en->is_tagged ? &program->tagged_enums : &program->enums, en);
            break;
        }
        case PARSED_GLOBAL: arena_list_push(&program->globals, materialize_global(context, node)); break;
        case PARSED_FUNCTION: arena_list_push(&program->functions, materialize_function(context, node)); break;
        default: fatal_error("invalid frontend item node");
    }
}
#endif
