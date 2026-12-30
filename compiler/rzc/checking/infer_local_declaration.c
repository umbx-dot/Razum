#include "checking/inferred_local.h"

#include <string.h>

#include "analysis/analysis.h"
#include "common/diagnostics.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static bool expr_uses_name(const Expression *expr, const char *name) {
    if (expr == NULL) {
        return false;
    }
    switch (expr->kind) {
        case EXPRESSION_NAME:
            return strcmp(expr->name.name, name) == 0;
        case EXPRESSION_CALL:
            if (expr_uses_name(expr->call.callee, name)) {
                return true;
            }
            for (int i = 0; i < expr->call.arguments.count; i++) {
                if (expr_uses_name(LIST_AT(expr->call.arguments, Expression, i), name)) {
                    return true;
                }
            }
            return false;
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS:
            return expr_uses_name(expr->unary.operand, name);
        case EXPRESSION_FUNCTION:
            return expr->is_func_literal;
        case EXPRESSION_CAST:
            return expr_uses_name(expr->cast.operand, name);
        case EXPRESSION_BINARY:
            return expr_uses_name(expr->binary.left, name) || expr_uses_name(expr->binary.right, name);
        case EXPRESSION_INDEX:
            return expr_uses_name(expr->index.base, name) || expr_uses_name(expr->index.index, name);
        case EXPRESSION_FIELD:
            return expr_uses_name(expr->field.base, name);
        case EXPRESSION_CONDITIONAL:
            return expr_uses_name(expr->conditional.condition, name) ||
                   expr_uses_name(expr->conditional.when_true, name) ||
                   expr_uses_name(expr->conditional.when_false, name);
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                if (expr_uses_name(LIST_AT(expr->list, Expression, i), name)) {
                    return true;
                }
            }
            return false;
        case EXPRESSION_NEW:
            return expr_uses_name(expr->allocation.count, name);
        default:
            return false;
    }
}

static bool target_uses_name(const Expression *expr, const char *name) {
    while (expr != NULL) {
        if (expr->kind == EXPRESSION_NAME) {
            return strcmp(expr->name.name, name) == 0;
        }
        if (expr->kind == EXPRESSION_INDEX) {
            expr = expr->index.base;
        } else if (expr->kind == EXPRESSION_FIELD) {
            expr = expr->field.base;
        } else {
            return false;
        }
    }
    return false;
}

static bool stmt_writes_name_after(const Statement *stmt, const Statement *target, const char *name, bool *seen) {
    if (stmt == NULL) {
        return false;
    }
    if (stmt == target) {
        *seen = true;
        return false;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                if (stmt_writes_name_after(LIST_AT(stmt->block, Statement, i), target, name, seen)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_ASSIGNMENT:
            return *seen && target_uses_name(stmt->assignment.target, name);
        case STATEMENT_INCREMENT:
            return *seen && target_uses_name(stmt->increment.target, name);
        case STATEMENT_IF:
            return stmt_writes_name_after(stmt->if_statement.then_branch, target, name, seen) ||
                   stmt_writes_name_after(stmt->if_statement.else_branch, target, name, seen);
        case STATEMENT_WHILE:
            return stmt_writes_name_after(stmt->while_statement.body, target, name, seen);
        case STATEMENT_FOR:
            return stmt_writes_name_after(stmt->for_statement.body, target, name, seen);
        default:
            return false;
    }
}

static bool stmt_uses_name_after(const Statement *stmt, const Statement *target, const char *name, bool *seen) {
    if (stmt == NULL) {
        return false;
    }
    if (stmt == target) {
        *seen = true;
        return false;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                if (stmt_uses_name_after(LIST_AT(stmt->block, Statement, i), target, name, seen)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_DECLARATION:
            return *seen && expr_uses_name(stmt->declaration.initial, name);
        case STATEMENT_ASSIGNMENT:
            return *seen && (expr_uses_name(stmt->assignment.target, name) || expr_uses_name(stmt->assignment.value, name));
        case STATEMENT_INCREMENT:
            return *seen && expr_uses_name(stmt->increment.target, name);
        case STATEMENT_IF:
            if (*seen && expr_uses_name(stmt->if_statement.condition, name)) {
                return true;
            }
            return stmt_uses_name_after(stmt->if_statement.then_branch, target, name, seen) ||
                   stmt_uses_name_after(stmt->if_statement.else_branch, target, name, seen);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            if (*seen && expr_uses_name(stmt->while_statement.condition, name)) {
                return true;
            }
            return stmt_uses_name_after(stmt->while_statement.body, target, name, seen);
        case STATEMENT_FOR:
            if (stmt_uses_name_after(stmt->for_statement.initial, target, name, seen)) {
                return true;
            }
            if (*seen && (expr_uses_name(stmt->for_statement.condition, name) || expr_uses_name(stmt->for_statement.iterable, name))) {
                return true;
            }
            return stmt_uses_name_after(stmt->for_statement.body, target, name, seen) ||
                   stmt_uses_name_after(stmt->for_statement.step, target, name, seen);
        case STATEMENT_SWITCH:
            if (*seen && expr_uses_name(stmt->switch_statement.value, name)) {
                return true;
            }
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                if (stmt_uses_name_after(LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, target, name, seen)) {
                    return true;
                }
            }
            return false;
        case STATEMENT_RETURN:
            return *seen && expr_uses_name(stmt->return_value, name);
        case STATEMENT_CALL:
            return *seen && expr_uses_name(stmt->call, name);
        case STATEMENT_MULTI_BIND:
            return *seen && expr_uses_name(stmt->multi_bind.call, name);
        case STATEMENT_DEFER:
            return stmt_uses_name_after(stmt->defer_body, target, name, seen);
        case STATEMENT_GO:
            if (*seen && expr_uses_name(stmt->go_statement.call, name)) {
                return true;
            }
            for (int i = 0; i < stmt->go_statement.arguments.count; i++) {
                if (*seen && expr_uses_name(LIST_AT(stmt->go_statement.arguments, Expression, i), name)) {
                    return true;
                }
            }
            return stmt_uses_name_after(stmt->go_statement.body, target, name, seen);
        default:
            return false;
    }
}

static ValueType width_of(LocalRange range) {
#ifdef RAZUM_NATIVE_FRONTEND
    return (ValueType)rzc_infer_width(range.minimum, range.maximum, range.floating ? 1 : 0, range.unknown ? 1 : 0);
#else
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
#endif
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
    if (value->is_func_literal && bind_closure_declaration(checker, statement, value)) {
        return;
    }
    if (value->kind == EXPRESSION_LIST && !value->is_format) {
        Shape *shape = NULL;
        if (value->shape != NULL && value->shape->kind == TYPE_STRUCT) {
            shape = (Shape *)value->shape;
            resolve_shape(checker->program, shape);
            check_initial_value(checker, shape, value, statement->declaration.name);
        } else if (value->shape != NULL && value->shape->kind == TYPE_ARRAY && value->shape->count < 0) {
            check_slice_literal(checker, value);
            shape = (Shape *)value->shape;
        } else {
            shape = infer_collection_shape(checker, value);
        }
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
        if (value->kind == EXPRESSION_CALL && value->call.is_slice && shape->pointer_mode == POINTER_EXCLUSIVE) {
            bool seen = false;
            if (!stmt_writes_name_after(checker->function->body, statement, statement->declaration.name, &seen)) {
                shape->pointer_mode = POINTER_SHARED;
            }
        }
        if (value->kind == EXPRESSION_NAME && managed_array(shape) && shape->pointer_mode == POINTER_OWNED) {
            bool seen = false;
            if (stmt_uses_name_after(checker->function->body, statement, value->name.name, &seen)) {
                shape->pointer_mode = POINTER_SHARED;
                shape->count = -1;
            }
        }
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
