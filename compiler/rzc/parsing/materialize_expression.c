#include "parsing/native_parser.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include <stdio.h>
#include <string.h>

#include "common/arena.h"

static void materialize_list(PointerList *list, const ParseNode *nodes, int first) {
    for (int index = first; index != 0; index = nodes[index].next) {
        arena_list_push(list, materialize_expression(nodes, index));
    }
}

static void materialize_shape_list(PointerList *list, const ParseNode *nodes, int first) {
    for (int index = first; index != 0; index = nodes[index].next) {
        arena_list_push(list, materialize_shape(nodes, index));
    }
}

static void materialize_collection(Expression *expression, const ParseNode *nodes, const ParseNode *node) {
    enum { MAP = 1, FORMAT = 2, SLICE_LIT = 3, GENERIC_STRUCT_LIT = 4 };
    materialize_list(&expression->list, nodes, node->first);
    expression->is_format = node->detail == FORMAT;
    if (node->detail == MAP) {
        PointerList *keys = arena_alloc(sizeof *keys);
        for (int index = node->second; index != 0; index = nodes[index].next) {
            arena_list_push(keys, nodes[index].token);
        }
        expression->literal_keys = keys;
    } else if (node->detail == SLICE_LIT || node->detail == GENERIC_STRUCT_LIT) {
        expression->shape = materialize_shape(nodes, node->third);
    } else if (node->token != NULL) {
        const Token *name = (const Token *)node->token;
        Shape *shape = new_shape(TYPE_STRUCT, name->line, name->column);
        shape->struct_name = name->text;
        expression->shape = shape;
    }
    if (node->detail != MAP && node->flags != 0 && node->second != 0) {
        PointerList *fields = arena_alloc(sizeof *fields);
        for (int index = node->second; index != 0; index = nodes[index].next) {
            const Token *fname = (const Token *)nodes[index].token;
            arena_list_push(fields, (void *)fname->text);
        }
        expression->named_fields = fields;
    }
}

Expression *materialize_expression(const ParseNode *nodes, int index) {
    if (index == 0) {
        return NULL;
    }
    const ParseNode *node = &nodes[index];
    const Token *token = (const Token *)node->token;
    const FormatPart *part = (const FormatPart *)node->part;
    if (node->kind == 18) {
        Expression *expression = new_expression(EXPRESSION_UNARY, node->line, node->column);
        expression->is_try = true;
        expression->unary.operand = materialize_expression(nodes, node->first);
        return expression;
    }
    if (node->kind == 20) {
        Expression *expression = new_expression(EXPRESSION_TYPE_ASSERT, node->line, node->column);
        expression->type_assert.operand = materialize_expression(nodes, node->first);
        expression->type_assert.target = materialize_shape(nodes, node->second);
        return expression;
    }
    if (node->kind == 19) {
        Function *lit = arena_alloc(sizeof *lit);
        lit->line = node->line;
        lit->column = node->column;
        lit->return_shape = materialize_shape(nodes, node->first);
        lit->return_type = lit->return_shape->kind;
        for (int id = node->second; id != 0; id = nodes[id].next) {
            const ParseNode *child = &nodes[id];
            Parameter *param = arena_alloc(sizeof *param);
            if (child->token != NULL) {
                param->name = ((const Token *)child->token)->text;
                param->shape = materialize_shape(nodes, child->first);
                param->type = param->shape->kind;
            } else {
                char name_buf[32];
                snprintf(name_buf, sizeof name_buf, "@ret_%d", lit->extra_returns + 1);
                param->name = arena_copy_text(name_buf, strlen(name_buf));
                Shape *pointer = new_shape(TYPE_POINTER, child->line, child->column);
                pointer->element = materialize_shape(nodes, child->first);
                param->shape = pointer;
                param->type = TYPE_POINTER;
                lit->extra_returns++;
            }
            param->line = child->line;
            param->column = child->column;
            arena_list_push(&lit->parameters, param);
        }
        lit->body = materialize_statement(nodes, node->third);
        Expression *expression = new_expression(EXPRESSION_FUNCTION, node->line, node->column);
        expression->is_func_literal = true;
        expression->function_value = lit;
        return expression;
    }
    Expression *expression = new_expression((ExpressionKind)node->kind, node->line, node->column);
    switch (expression->kind) {
        case EXPRESSION_INT:
            expression->int_literal.value = (int64_t)node->value;
            expression->int_literal.literal_type = (ValueType)node->detail;
            expression->int_literal.too_large = node->flags != 0;
            break;
        case EXPRESSION_DOUBLE:
            expression->double_literal = node->flags != 0 ? -token->double_value : token->double_value;
            break;
        case EXPRESSION_STRING:
            expression->string.bytes = part != NULL ? part->bytes : token->string_value;
            expression->string.length = part != NULL ? part->length : token->string_length;
            break;
        case EXPRESSION_NAME:
            expression->name.name = token->text;
            if (node->flags != 0 && node->third != 0) {
                expression->shape = materialize_shape(nodes, node->third);
            }
            break;
        case EXPRESSION_CALL:
            if (token != NULL) {
                expression->call.name = token->text;
            } else {
                expression->call.callee = materialize_expression(nodes, node->first);
            }
            materialize_list(&expression->call.arguments, nodes, node->second);
            materialize_shape_list(&expression->call.type_args, nodes, node->third);
            break;
        case EXPRESSION_UNARY:
            expression->unary.operator = (Operator)node->detail;
            expression->unary.operand = materialize_expression(nodes, node->first);
            break;
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS:
            expression->unary.operand = materialize_expression(nodes, node->first);
            break;
        case EXPRESSION_BINARY:
            expression->binary.operator = (Operator)node->detail;
            expression->binary.left = materialize_expression(nodes, node->first);
            expression->binary.right = materialize_expression(nodes, node->second);
            break;
        case EXPRESSION_CAST:
            expression->cast.shape = materialize_shape(nodes, node->first);
            expression->cast.target = expression->cast.shape->kind;
            expression->cast.operand = materialize_expression(nodes, node->second);
            break;
        case EXPRESSION_INDEX:
            if (node->flags != 0) {
                Expression *base = materialize_expression(nodes, node->first);
                Expression *lo = node->second != 0 ? materialize_expression(nodes, node->second) :
                                 new_expression(EXPRESSION_INT, node->line, node->column);
                Expression *hi = node->third != 0 ? materialize_expression(nodes, node->third) : NULL;
                if (hi == NULL) {
                    hi = new_expression(EXPRESSION_FIELD, node->line, node->column);
                    hi->field.base = base;
                    hi->field.name = "length";
                }
                Expression *len_expr = hi;
                if (node->second != 0) {
                    len_expr = new_expression(EXPRESSION_BINARY, node->line, node->column);
                    len_expr->binary.operator = OP_SUBTRACT;
                    len_expr->binary.left = hi;
                    len_expr->binary.right = lo;
                }
                expression->kind = EXPRESSION_CALL;
                expression->call.name = "slice";
                arena_list_push(&expression->call.arguments, base);
                arena_list_push(&expression->call.arguments, lo);
                arena_list_push(&expression->call.arguments, len_expr);
                break;
            }
            expression->index.base = materialize_expression(nodes, node->first);
            expression->index.index = materialize_expression(nodes, node->second);
            break;
        case EXPRESSION_FIELD:
            expression->field.base = materialize_expression(nodes, node->first);
            expression->field.name = token->text;
            break;
        case EXPRESSION_LIST:
            materialize_collection(expression, nodes, node);
            break;
        case EXPRESSION_CONDITIONAL:
            expression->conditional.condition = materialize_expression(nodes, node->first);
            expression->conditional.when_true = materialize_expression(nodes, node->second);
            expression->conditional.when_false = materialize_expression(nodes, node->third);
            break;
        case EXPRESSION_NEW:
            expression->allocation.element = materialize_shape(nodes, node->first);
            expression->allocation.count = materialize_expression(nodes, node->second);
            expression->allocation.checked = node->flags != 0;
            break;
        case EXPRESSION_SIZEOF:
            expression->size_of = materialize_shape(nodes, node->first);
            break;
        default:
            fatal_error("invalid frontend expression node");
    }
    return expression;
}
#endif
