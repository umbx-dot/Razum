#include "checking/inferred_local.h"

#include "analysis/analysis.h"
#include "common/diagnostics.h"

static ValueType width_of(LocalRange range) {
    if (range.floating) {
        return TYPE_DOUBLE;
    }
    if (range.unknown) {
        return TYPE_LONG;
    }
    if (range.minimum >= 0 && range.maximum <= UINT8_MAX) {
        return TYPE_BYTE;
    }
    if (range.minimum >= INT8_MIN && range.maximum <= INT8_MAX) {
        return TYPE_SBYTE;
    }
    if (range.minimum >= INT16_MIN && range.maximum <= INT16_MAX) {
        return TYPE_SHORT;
    }
    if (range.minimum >= 0 && range.maximum <= UINT16_MAX) {
        return TYPE_USHORT;
    }
    if (range.minimum >= INT32_MIN && range.maximum <= INT32_MAX) {
        return TYPE_INT;
    }
    if (range.minimum >= 0 && range.maximum <= UINT32_MAX) {
        return TYPE_UINT;
    }
    return TYPE_LONG;
}

static LocalRange integer_type_range(ValueType type) {
    const TypeInfo *info = type_info(type);
    int bits = info->size * 8;
    if (info->is_signed) {
        int64_t maximum = INT64_MAX >> (64 - bits);
        return (LocalRange){.minimum = -maximum - 1, .maximum = maximum, .has_integer = true};
    }
    return (LocalRange){.maximum = (int64_t)(UINT64_MAX >> (64 - bits)), .has_integer = true};
}

void infer_local_declaration(Checker *checker, Statement *statement) {
    Expression *value = statement->declaration.initial;
    if (value->kind == EXPRESSION_LIST && !value->is_format) {
        Shape *shape = infer_collection_shape(checker, value);
        statement->declaration.shape = shape;
        statement->declaration.type = shape->kind;
        statement->declaration.symbol = scopes_declare(&checker->scopes, statement->declaration.name, shape, SYMBOL_LOCAL,
                                                        statement->line, statement->column, 0);
        statement->declaration.symbol->is_readonly = statement->declaration.is_readonly;
        return;
    }
    ValueType type = check_any_expression(checker, value);
    LocalRange range = {0};
    inferred_local_value(&range, value);
    int64_t integer = 0;
    bool plain_integer = is_integer(type) && type != TYPE_CHAR && type != TYPE_ULONG &&
                         (value->shape == NULL || value->shape->enumeration == NULL);
    bool constant_integer = plain_integer && inferred_local_integer(value, &integer);
    if (!constant_integer && plain_integer && type_info(type)->is_signed &&
        (value->kind == EXPRESSION_BINARY || value->kind == EXPRESSION_CONDITIONAL)) {
        const Expression *constant = try_fold_integer(value);
        if (constant != NULL && constant->kind == EXPRESSION_INT && !constant->int_literal.too_large) {
            integer = constant->int_literal.value;
            constant_integer = true;
            range = (LocalRange){.minimum = integer, .maximum = integer, .has_integer = true};
        }
    }
    bool infer_integer = constant_integer ||
                         (plain_integer && !statement->declaration.is_readonly && value->kind != EXPRESSION_CAST);
    if (infer_integer && !constant_integer) {
        range = integer_type_range(type);
    }
    bool infer_text = type == TYPE_STRING && value->kind == EXPRESSION_STRING;
    if ((infer_integer || infer_text) && !statement->declaration.is_readonly) {
        range = inferred_local_range(checker->function, statement, range);
    }
    if (infer_integer) {
        type = width_of(range);
        if (constant_integer && is_integer(type)) {
            *value = (Expression){.kind = EXPRESSION_INT, .line = value->line, .column = value->column,
                                  .type = type, .int_literal = {.value = integer, .literal_type = TYPE_UNKNOWN}};
        }
    } else if (infer_text && !range.unknown && !range.wide_text) {
        text_as_char(value);
        type = TYPE_CHAR;
    }
    if (type == TYPE_VOID || (type == TYPE_POINTER && value->shape == NULL) ||
        (type == TYPE_ARRAY && value->shape->count < 0 && !managed_array(value->shape))) {
        compile_error(value->line, value->column, "cannot infer storage for '%s'; give it an explicit type",
                      statement->declaration.name);
    }
    Shape *shape = new_shape(type, statement->line, statement->column);
    if (type == value->type && value->shape != NULL) {
        *shape = *value->shape;
    }
    if (!is_aggregate(type) && !can_store_shape(shape, value)) {
        compile_error(value->line, value->column, "initializer does not fit inferred type %s", describe_shape(shape));
    }
    statement->declaration.shape = shape;
    statement->declaration.type = type;
    Symbol *symbol = scopes_declare(&checker->scopes, statement->declaration.name, shape, SYMBOL_LOCAL,
                                   statement->line, statement->column, 0);
    symbol->is_readonly = statement->declaration.is_readonly;
    symbol->inferred_storage = infer_integer && is_integer(type);
    symbol->compact_integer = is_integer(type) && type_info(type)->size < 8 && !contains_asm(checker->function->body);
    statement->declaration.symbol = symbol;
}
