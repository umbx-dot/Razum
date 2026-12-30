#include "parsing/parsing.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

typedef struct {
    const char *text;
    Operator operator;
} BinaryOperator;

static const BinaryOperator LEVEL_OR[] = {{"||", OP_OR}, {NULL, 0}};
static const BinaryOperator LEVEL_AND[] = {{"&&", OP_AND}, {NULL, 0}};
static const BinaryOperator LEVEL_BIT_OR[] = {{"|", OP_BIT_OR}, {NULL, 0}};
static const BinaryOperator LEVEL_BIT_XOR[] = {{"^", OP_BIT_XOR}, {NULL, 0}};
static const BinaryOperator LEVEL_BIT_AND[] = {{"&", OP_BIT_AND}, {NULL, 0}};
static const BinaryOperator LEVEL_EQUALITY[] = {{"==", OP_EQUAL}, {"!=", OP_NOT_EQUAL}, {NULL, 0}};
static const BinaryOperator LEVEL_ORDER[] = {
    {"<", OP_LESS}, {"<=", OP_LESS_EQUAL}, {">", OP_GREATER}, {">=", OP_GREATER_EQUAL}, {NULL, 0},
};
static const BinaryOperator LEVEL_SHIFT[] = {{"<<", OP_SHIFT_LEFT}, {">>", OP_SHIFT_RIGHT}, {NULL, 0}};
static const BinaryOperator LEVEL_SUM[] = {{"+", OP_ADD}, {"-", OP_SUBTRACT}, {NULL, 0}};
static const BinaryOperator LEVEL_PRODUCT[] = {
    {"*", OP_MULTIPLY}, {"/", OP_DIVIDE}, {"%", OP_REMAINDER}, {NULL, 0},
};
static const BinaryOperator *const LEVELS[] = {
    LEVEL_OR, LEVEL_AND, LEVEL_BIT_OR, LEVEL_BIT_XOR, LEVEL_BIT_AND, LEVEL_EQUALITY, LEVEL_ORDER, LEVEL_SHIFT, LEVEL_SUM, LEVEL_PRODUCT,
};
enum { LEVEL_COUNT = sizeof LEVELS / sizeof LEVELS[0] };

static const BinaryOperator *match_operator(const TokenStream *stream, int level) {
    for (const BinaryOperator *candidate = LEVELS[level]; candidate->text != NULL; candidate++) {
        if (stream_is_operator(stream, candidate->text, 0)) {
            return candidate;
        }
    }
    return NULL;
}

bool starts_binary_operator(const TokenStream *stream, int offset) {
    TokenStream probe = *stream;
    probe.index += offset;
    for (int level = 0; level < LEVEL_COUNT; level++) {
        if (match_operator(&probe, level) != NULL) {
            return true;
        }
    }
    return false;
}

static Expression *parse_binary(TokenStream *stream, int level) {
    if (level == LEVEL_COUNT) {
        return parse_unary(stream);
    }
    Expression *left = parse_binary(stream, level + 1);
    const BinaryOperator *found;
    while (stream->index > 0 && stream_current(stream)->line == stream_peek(stream, -1)->line &&
           (found = match_operator(stream, level)) != NULL) {
        const Token *token = stream_advance(stream);
        Expression *binary = new_expression(EXPRESSION_BINARY, token->line, token->column);
        binary->binary.operator = found->operator;
        binary->binary.left = left;
        binary->binary.right = parse_binary(stream, level + 1);
        left = binary;
    }
    return left;
}

static Expression *negate(const Token *token, Expression *operand) {
    if (operand->kind == EXPRESSION_INT && operand->int_literal.literal_type == TYPE_UNKNOWN) {
        if (operand->int_literal.too_large && (uint64_t)operand->int_literal.value != (uint64_t)INT64_MIN) {
            compile_error(token->line, token->column, "-%" PRIu64 " does not fit in an int; the smallest int is -9223372036854775808",
                          (uint64_t)operand->int_literal.value);
        }
        operand->int_literal.value = operand->int_literal.too_large ? INT64_MIN : -operand->int_literal.value;
        operand->int_literal.too_large = false;
        operand->line = token->line;
        operand->column = token->column;
        return operand;
    }
    if (operand->kind == EXPRESSION_DOUBLE) {
        operand->double_literal = -operand->double_literal;
        operand->line = token->line;
        operand->column = token->column;
        return operand;
    }
    Expression *unary = new_expression(EXPRESSION_UNARY, token->line, token->column);
    unary->unary.operator = OP_NEGATE;
    unary->unary.operand = operand;
    return unary;
}

static bool starts_parenthesized_cast(const TokenStream *stream) {
    if (!stream_is_operator(stream, "(", 0)) {
        return false;
    }
    const Token *next = stream_peek(stream, 1);
    bool starts_complex = stream_is_operator(stream, "*", 1) ||
                          stream_is_operator(stream, "[", 1) ||
                          (next->kind == TOKEN_KEYWORD && strcmp(next->text, "func") == 0);
    if (!starts_complex) {
        return false;
    }
    int depth = 1;
    for (int offset = 1;; offset++) {
        const Token *token = stream_peek(stream, offset);
        if (token->kind == TOKEN_END) {
            return false;
        }
        if (stream_is_operator(stream, "(", offset)) {
            depth++;
        } else if (stream_is_operator(stream, ")", offset)) {
            if (--depth == 0) {
                return stream_is_operator(stream, "(", offset + 1);
            }
        }
    }
}

Expression *parse_postfix(TokenStream *stream, Expression *base) {
    for (;;) {
        const Token *token = stream_current(stream);
        bool same_line = stream->index > 0 && token->line == stream_peek(stream, -1)->line;
        if (same_line && stream_is_operator(stream, "(", 0)) {
            Expression *call = new_expression(EXPRESSION_CALL, token->line, token->column);
            call->call.callee = base;
            call->call.arguments = parse_arguments(stream);
            base = call;
        } else if (same_line && stream_accept_operator(stream, "[")) {
            Expression *lo = NULL;
            Expression *hi = NULL;
            bool is_slice_expr = false;
            if (stream_accept_operator(stream, ":")) {
                is_slice_expr = true;
                lo = new_expression(EXPRESSION_INT, token->line, token->column);
                lo->int_literal.value = 0;
                if (!stream_is_operator(stream, "]", 0)) {
                    hi = parse_expression(stream);
                }
            } else {
                Expression *first = parse_expression(stream);
                if (stream_accept_operator(stream, ":")) {
                    is_slice_expr = true;
                    lo = first;
                    if (!stream_is_operator(stream, "]", 0)) {
                        hi = parse_expression(stream);
                    }
                } else {
                    stream_expect_operator(stream, "]");
                    Expression *index = new_expression(EXPRESSION_INDEX, token->line, token->column);
                    index->index.base = base;
                    index->index.index = first;
                    base = index;
                }
            }
            if (is_slice_expr) {
                stream_expect_operator(stream, "]");
                if (hi == NULL) {
                    hi = new_expression(EXPRESSION_FIELD, token->line, token->column);
                    hi->field.base = base;
                    hi->field.name = "length";
                }
                Expression *len_expr = hi;
                if (!(lo->kind == EXPRESSION_INT && lo->int_literal.value == 0)) {
                    len_expr = new_expression(EXPRESSION_BINARY, token->line, token->column);
                    len_expr->binary.operator = OP_SUBTRACT;
                    len_expr->binary.left = hi;
                    len_expr->binary.right = lo;
                }
                Expression *call = new_expression(EXPRESSION_CALL, token->line, token->column);
                call->call.name = "slice";
                arena_list_push(&call->call.arguments, base);
                arena_list_push(&call->call.arguments, lo);
                arena_list_push(&call->call.arguments, len_expr);
                base = call;
            }
        } else if (stream_accept_operator(stream, ".")) {
            if (stream_accept_operator(stream, "(")) {
                Expression *assert_expr = new_expression(EXPRESSION_TYPE_ASSERT, token->line, token->column);
                assert_expr->type_assert.operand = base;
                assert_expr->type_assert.target = parse_shape(stream);
                stream_expect_operator(stream, ")");
                base = assert_expr;
                continue;
            }
            Expression *field = new_expression(EXPRESSION_FIELD, token->line, token->column);
            field->field.base = base;
            field->field.name = stream_expect_name(stream, "a field name after '.'")->text;
            if (starts_generic_brackets(stream, 0, "(")) {
                PointerList type_args = parse_type_args(stream);
                const Token *call_tok = stream_current(stream);
                Expression *call = new_expression(EXPRESSION_CALL, call_tok->line, call_tok->column);
                call->call.callee = field;
                call->call.type_args = type_args;
                call->call.arguments = parse_arguments(stream);
                base = call;
            } else {
                base = field;
            }
        } else if (starts_postfix_try(stream)) {
            stream_advance(stream);
            Expression *try_expr = new_expression(EXPRESSION_UNARY, token->line, token->column);
            try_expr->is_try = true;
            try_expr->unary.operand = base;
            base = try_expr;
        } else {
            return base;
        }
    }
}

static Expression *parse_type_conversion(TokenStream *stream, const Token *start, Shape *shape) {
    if (shape->kind == TYPE_VOID) {
        compile_error(start->line, start->column, "a value cannot be converted to void");
    }
    stream_expect_operator(stream, "(");
    Expression *cast = new_expression(EXPRESSION_CAST, start->line, start->column);
    cast->cast.target = shape->kind;
    cast->cast.shape = shape;
    cast->cast.operand = parse_expression(stream);
    stream_expect_operator(stream, ")");
    return parse_postfix(stream, cast);
}

static void parse_literal_param_group(TokenStream *stream, PointerList *parameters) {
    PointerList names = {0};
    do {
        arena_list_push(&names, (void *)stream_expect_name(stream, "a parameter name"));
    } while (stream_accept_operator(stream, ","));
    Shape *shape = parse_shape(stream);
    for (int index = 0; index < names.count; index++) {
        const Token *name = LIST_AT(names, Token, index);
        Parameter *param = arena_alloc(sizeof *param);
        param->name = name->text;
        if (index == 0) {
            param->shape = shape;
        } else {
            Shape *copy = arena_alloc(sizeof *copy);
            *copy = *shape;
            param->shape = copy;
        }
        param->type = param->shape->kind;
        param->line = name->line;
        param->column = name->column;
        arena_list_push(parameters, param);
    }
}

static Expression *parse_func_literal(TokenStream *stream, const Token *start) {
    Function *lit = arena_alloc(sizeof *lit);
    lit->line = start->line;
    lit->column = start->column;
    stream_expect_operator(stream, "(");
    if (!stream_is_operator(stream, ")", 0)) {
        do {
            parse_literal_param_group(stream, &lit->parameters);
        } while (stream_accept_operator(stream, ","));
    }
    stream_expect_operator(stream, ")");
    bool has_return = !stream_is_operator(stream, "{", 0) && !stream_at_statement_end(stream, 0);
    if (has_return && stream_accept_operator(stream, "(")) {
        lit->return_shape = parse_shape(stream);
        while (stream_accept_operator(stream, ",")) {
            Shape *extra = parse_shape(stream);
            Shape *pointer = new_shape(TYPE_POINTER, extra->line, extra->column);
            pointer->element = extra;
            char name_buf[32];
            snprintf(name_buf, sizeof name_buf, "@ret_%d", lit->extra_returns + 1);
            Parameter *out_param = arena_alloc(sizeof *out_param);
            out_param->name = arena_copy_text(name_buf, strlen(name_buf));
            out_param->shape = pointer;
            out_param->type = TYPE_POINTER;
            out_param->line = extra->line;
            out_param->column = extra->column;
            arena_list_push(&lit->parameters, out_param);
            lit->extra_returns++;
        }
        stream_expect_operator(stream, ")");
    } else if (has_return) {
        lit->return_shape = parse_shape(stream);
    } else {
        lit->return_shape = new_shape(TYPE_VOID, start->line, start->column);
    }
    lit->return_type = lit->return_shape->kind;
    lit->body = parse_block(stream);
    Expression *expr = new_expression(EXPRESSION_FUNCTION, start->line, start->column);
    expr->is_func_literal = true;
    expr->function_value = lit;
    return parse_postfix(stream, expr);
}

static Expression *parse_primary(TokenStream *stream) {
    const Token *token = stream_current(stream);
    Expression *expression;
    if (stream_is_type(stream, 0) && stream_is_operator(stream, "(", 1)) {
        Shape *shape = parse_shape(stream);
        return parse_type_conversion(stream, token, shape);
    }
    if (starts_parenthesized_cast(stream)) {
        stream_advance(stream);
        Shape *shape = parse_shape(stream);
        stream_expect_operator(stream, ")");
        return parse_type_conversion(stream, token, shape);
    }
    switch (token->kind) {
        case TOKEN_INT:
            expression = new_expression(EXPRESSION_INT, token->line, token->column);
            expression->int_literal.too_large = token->int_value > INT64_MAX;
            expression->int_literal.value = (int64_t)token->int_value;
            break;
        case TOKEN_CHAR:
            expression = new_expression(EXPRESSION_INT, token->line, token->column);
            expression->int_literal.value = (int64_t)token->int_value;
            expression->int_literal.literal_type = TYPE_CHAR;
            break;
        case TOKEN_DOUBLE:
            expression = new_expression(EXPRESSION_DOUBLE, token->line, token->column);
            expression->double_literal = token->double_value;
            break;
        case TOKEN_STRING:
            stream_advance(stream);
            expression = new_expression(EXPRESSION_STRING, token->line, token->column);
            expression->string.bytes = token->string_value;
            expression->string.length = token->string_length;
            return parse_postfix(stream, expression);
        case TOKEN_FORMAT:
            stream_advance(stream);
            return parse_format(token);
        case TOKEN_NAME:
            if (strcmp(token->text, "new") == 0 && stream_is_operator(stream, "(", 1)) {
                stream_advance(stream);
                stream_advance(stream);
                expression = new_expression(EXPRESSION_NEW, token->line, token->column);
                expression->allocation.element = parse_shape(stream);
                if (stream_accept_operator(stream, ",")) {
                    expression->allocation.count = parse_expression(stream);
                }
                stream_expect_operator(stream, ")");
                return expression;
            }
            if (strcmp(token->text, "make") == 0 && stream_is_operator(stream, "(", 1) && stream_is_operator(stream, "[", 2)) {
                stream_advance(stream);
                stream_advance(stream);
                Shape *slice = parse_shape(stream);
                if (slice->kind != TYPE_ARRAY || slice->count >= 0) {
                    compile_error(slice->line, slice->column, "make needs a slice type, as in make([]int, n)");
                }
                stream_expect_operator(stream, ",");
                expression = new_expression(EXPRESSION_NEW, token->line, token->column);
                expression->allocation.element = (Shape *)slice->element;
                expression->allocation.count = parse_expression(stream);
                expression->allocation.checked = true;
                stream_expect_operator(stream, ")");
                return expression;
            }
            if (strcmp(token->text, "sizeof") == 0 && stream_is_operator(stream, "(", 1)) {
                stream_advance(stream);
                stream_advance(stream);
                expression = new_expression(EXPRESSION_SIZEOF, token->line, token->column);
                expression->size_of = parse_shape(stream);
                stream_expect_operator(stream, ")");
                return expression;
            }
            if (!stream->no_struct_lit && starts_generic_brackets(stream, 1, "{")) {
                Shape *shape = parse_shape(stream);
                Expression *list = parse_collection_literal(stream, "}", false);
                list->shape = shape;
                return parse_postfix(stream, list);
            }
            if (starts_generic_brackets(stream, 1, ".") &&
                !(stream_peek(stream, 2)->kind == TOKEN_NAME && stream_is_operator(stream, "]", 3))) {
                Shape *shape = parse_shape(stream);
                stream_expect_operator(stream, ".");
                const Token *vname = stream_expect_name(stream, "a variant name after '.'");
                Expression *base_name = new_expression(EXPRESSION_NAME, token->line, token->column);
                base_name->name.name = token->text;
                base_name->shape = shape;
                Expression *field = new_expression(EXPRESSION_FIELD, vname->line, vname->column);
                field->field.base = base_name;
                field->field.name = vname->text;
                return parse_postfix(stream, field);
            }
            if (!stream->no_struct_lit && stream_is_operator(stream, "{", 1) &&
                stream_peek(stream, 1)->line == token->line) {
                stream_advance(stream);
                Expression *list = parse_collection_literal(stream, "}", false);
                Shape *shape = new_shape(TYPE_STRUCT, token->line, token->column);
                shape->struct_name = token->text;
                list->shape = shape;
                return parse_postfix(stream, list);
            }
            stream_advance(stream);
            if (starts_generic_brackets(stream, 0, "(")) {
                PointerList type_args = parse_type_args(stream);
                expression = new_expression(EXPRESSION_CALL, token->line, token->column);
                expression->call.name = token->text;
                expression->call.type_args = type_args;
                expression->call.arguments = parse_arguments(stream);
                expression = parse_postfix(stream, expression);
            } else if (stream_is_operator(stream, "(", 0)) {
                expression = new_expression(EXPRESSION_CALL, token->line, token->column);
                expression->call.name = token->text;
                expression->call.arguments = parse_arguments(stream);
                expression = parse_postfix(stream, expression);
            } else {
                expression = new_expression(EXPRESSION_NAME, token->line, token->column);
                expression->name.name = token->text;
                expression = parse_postfix(stream, expression);
            }
            return expression;
        default:
            if (stream_is_operator(stream, "[", 0) && stream_is_operator(stream, "]", 1)) {
                Shape *slice_shape = parse_shape(stream);
                if (slice_shape->kind != TYPE_ARRAY || slice_shape->count >= 0) {
                    compile_error(slice_shape->line, slice_shape->column, "expected a slice literal like []int{1, 2, 3}");
                }
                if (stream_is_operator(stream, "(", 0)) {
                    return parse_type_conversion(stream, token, slice_shape);
                }
                if (!stream_is_operator(stream, "{", 0)) {
                    compile_error(stream_current(stream)->line, stream_current(stream)->column, "expected '{' or '(' after slice type");
                }
                Expression *list = parse_collection_literal(stream, "}", false);
                list->shape = slice_shape;
                return parse_postfix(stream, list);
            }
            if (stream_is_operator(stream, "[", 0)) {
                return parse_collection_literal(stream, "]", false);
            }
            if (stream_accept_keyword(stream, "nil")) {
                expression = new_expression(EXPRESSION_INT, token->line, token->column);
                expression->int_literal.literal_type = TYPE_POINTER;
                return expression;
            }
            if (stream_is_keyword(stream, "true") || stream_is_keyword(stream, "false")) {
                expression = new_expression(EXPRESSION_INT, token->line, token->column);
                expression->int_literal.value = stream_is_keyword(stream, "true");
                expression->int_literal.literal_type = TYPE_BOOL;
                break;
            }
            if (stream_accept_keyword(stream, "func")) {
                return parse_func_literal(stream, token);
            }
            if (stream_accept_operator(stream, "(")) {
                bool saved_no_lit = stream->no_struct_lit;
                stream->no_struct_lit = false;
                expression = parse_expression(stream);
                stream_expect_operator(stream, ")");
                stream->no_struct_lit = saved_no_lit;
                return parse_postfix(stream, expression);
            }
            compile_error(token->line, token->column, "expected a value, found %s", describe_token(token));
    }
    stream_advance(stream);
    return expression;
}

Expression *parse_unary(TokenStream *stream) {
    const Token *token = stream_current(stream);
    if (stream_accept_operator(stream, "-")) {
        return negate(token, parse_unary(stream));
    }
    if (stream_is_operator(stream, "!", 0) || stream_is_operator(stream, "~", 0)) {
        stream_advance(stream);
        Expression *unary = new_expression(EXPRESSION_UNARY, token->line, token->column);
        unary->unary.operator = token->text[0] == '!' ? OP_NOT : OP_BIT_NOT;
        unary->unary.operand = parse_unary(stream);
        return unary;
    }
    if (stream_is_operator(stream, "&", 0) || stream_is_operator(stream, "*", 0)) {
        stream_advance(stream);
        Expression *pointer = new_expression(token->text[0] == '&' ? EXPRESSION_ADDRESS : EXPRESSION_DEREF, token->line, token->column);
        pointer->unary.operand = parse_unary(stream);
        return pointer;
    }
    return parse_primary(stream);
}

Expression *parse_expression(TokenStream *stream) {
    Expression *condition = parse_binary(stream, 0);
    const Token *token = stream_current(stream);
    if (!stream_accept_operator(stream, "?")) {
        return condition;
    }
    Expression *conditional = new_expression(EXPRESSION_CONDITIONAL, token->line, token->column);
    conditional->conditional.condition = condition;
    conditional->conditional.when_true = parse_expression(stream);
    stream_expect_operator(stream, ":");
    conditional->conditional.when_false = parse_expression(stream);
    return conditional;
}
