#include "parsing/native_parser.h"

#ifdef RAZUM_NATIVE_FRONTEND
Shape *materialize_shape(const ParseNode *nodes, int index) {
    const ParseNode *node = &nodes[index];
    Shape *shape = new_shape((ValueType)node->detail, node->line, node->column);
    shape->pointer_mode = (PointerMode)(node->flags & 15);
    shape->nullable = (node->flags & 16) != 0;
    if (shape->kind == TYPE_STRUCT) {
        const Token *token = (const Token *)node->token;
        shape->struct_name = token->text;
        for (int arg = node->second; arg != 0; arg = nodes[arg].next) {
            arena_list_push(&shape->type_args, materialize_shape(nodes, arg));
        }
    } else if (shape->kind == TYPE_POINTER || shape->kind == TYPE_ARRAY) {
        shape->element = materialize_shape(nodes, node->first);
        if (shape->kind == TYPE_ARRAY) {
            shape->count = (int)(int64_t)node->value;
            shape->count_expression = materialize_expression(nodes, node->second);
        }
    } else if (shape->kind == TYPE_FUNCTION) {
        for (int parameter = node->second; parameter != 0; parameter = nodes[parameter].next) {
            arena_list_push(&shape->parameters, materialize_shape(nodes, parameter));
        }
        shape->result = materialize_shape(nodes, node->third);
    }
    return shape;
}
#endif
