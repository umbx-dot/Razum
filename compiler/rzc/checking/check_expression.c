#include "checking/checking.h"
#include "syntax/native_scalar.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static void require_numeric(const Expression *expression, const char *context) {
    if (!is_numeric(expression->type)) {
        compile_error(expression->line, expression->column, "%s needs a number, not %s", context, type_with_article(expression->type));
    }
}

void check_condition(Checker *checker, Expression *condition, const char *context) {
    ValueType type = check_expression(checker, condition);
    if (type != TYPE_BOOL && !is_address_value(type) && !is_integer(type)) {
        compile_error(condition->line, condition->column, "%s needs a bool or an integer, not %s; for a double write a comparison such as x != 0.0",
                      context, type_with_article(type));
    }
}

void char_beside_integer(const Expression *other, Expression *text) {
    bool is_text = text->kind == EXPRESSION_STRING || (text->kind == EXPRESSION_CONDITIONAL && text->type == TYPE_STRING);
    if (is_text && (other->type == TYPE_CHAR || (is_integer(other->type) && is_one_character_text(text)))) {
        text_as_char(text);
    }
}

static bool is_text_operand(const Expression *value) {
    if (value->type == TYPE_STRING) {
        return true;
    }
    return value->type == TYPE_ARRAY && value->shape != NULL && value->shape->element != NULL &&
           value->shape->element->kind == TYPE_CHAR;
}

static ValueType rewrite_text_equality(Checker *checker, Expression *expression, Expression *left, Expression *right, bool negated) {
    hoist_owned_temporary(checker, left);
    hoist_owned_temporary(checker, right);
    bool left_managed = managed_array(left->shape);
    bool right_managed = managed_array(right->shape);
    const char *helper = left_managed && right_managed ? "__rz_chars_equals" :
                         left_managed ? "__rz_chars_equals_string" :
                         right_managed ? "__rz_string_equals_chars" : "__rz_text_equals";
    Function *target = text_helper_function(checker->program, helper);
    if ((left_managed || right_managed) && checker->function != NULL) {
        checker->function->has_managed_values = true;
    }
    Expression *call = negated ? new_expression(EXPRESSION_CALL, expression->line, expression->column) : expression;
    call->kind = EXPRESSION_CALL;
    call->type = TYPE_BOOL;
    call->shape = target->return_shape;
    memset(&call->call, 0, sizeof call->call);
    call->call.name = target->name;
    call->call.target = target;
    arena_list_push(&call->call.arguments, left);
    arena_list_push(&call->call.arguments, right);
    if (negated) {
        expression->kind = EXPRESSION_UNARY;
        expression->type = TYPE_BOOL;
        expression->shape = target->return_shape;
        expression->unary.operator = OP_NOT;
        expression->unary.operand = call;
    }
    return TYPE_BOOL;
}

static ValueType rewrite_text_concat(Checker *checker, Expression *expression, Expression *left, Expression *right) {
    hoist_owned_temporary(checker, left);
    hoist_owned_temporary(checker, right);
    Function *target = text_helper_function(checker->program, "__rz_text_concat");
    if (checker->function != NULL) {
        checker->function->has_managed_values = true;
    }
    expression->kind = EXPRESSION_CALL;
    expression->type = target->return_type;
    expression->shape = target->return_shape;
    memset(&expression->call, 0, sizeof expression->call);
    expression->call.name = target->name;
    expression->call.target = target;
    arena_list_push(&expression->call.arguments, left);
    arena_list_push(&expression->call.arguments, right);
    return target->return_type;
}

static ValueType check_binary(Checker *checker, Expression *expression) {
    Operator operator = expression->binary.operator;
    Expression *left = expression->binary.left;
    Expression *right = expression->binary.right;
    char context[8];
    snprintf(context, sizeof context, "'%s'", operator_text(operator));
    if (operator == OP_AND || operator == OP_OR) {
        check_condition(checker, left, context);
        PointerList *previous = checker->hoist_target;
        PointerList rhs_hoist = {0};
        checker->hoist_target = previous != NULL ? &rhs_hoist : NULL;
        check_condition(checker, right, context);
        checker->hoist_target = previous;
        if (rhs_hoist.count > 0 && previous != NULL) {
            char buf[32];
            int n = snprintf(buf, sizeof buf, "@sc_%d", checker->temp_counter++);
            const char *sc_name = arena_copy_text(buf, (size_t)n);
            Shape *bshape = new_shape(TYPE_BOOL, expression->line, expression->column);
            Symbol *sym = scopes_declare(&checker->scopes, sc_name, bshape, SYMBOL_LOCAL, expression->line, expression->column, 0);
            sym->is_multi_return = true;
            Statement *decl = new_statement(STATEMENT_DECLARATION, expression->line, expression->column);
            decl->declaration.name = sc_name;
            decl->declaration.shape = bshape;
            decl->declaration.type = TYPE_BOOL;
            decl->declaration.initial = left;
            decl->declaration.symbol = sym;
            arena_list_push(previous, decl);
            Expression *sc_ref1 = new_expression(EXPRESSION_NAME, expression->line, expression->column);
            sc_ref1->name.name = sc_name;
            sc_ref1->name.symbol = sym;
            sc_ref1->type = TYPE_BOOL;
            sc_ref1->shape = bshape;
            Expression *guard_cond = sc_ref1;
            if (operator == OP_OR) {
                Expression *neg = new_expression(EXPRESSION_UNARY, expression->line, expression->column);
                neg->unary.operator = OP_NOT;
                neg->unary.operand = sc_ref1;
                neg->type = TYPE_BOOL;
                neg->shape = bshape;
                guard_cond = neg;
            }
            Statement *then_blk = new_statement(STATEMENT_BLOCK, expression->line, expression->column);
            for (int i = 0; i < rhs_hoist.count; i++) {
                arena_list_push(&then_blk->block, rhs_hoist.items[i]);
            }
            Expression *sc_ref2 = new_expression(EXPRESSION_NAME, expression->line, expression->column);
            sc_ref2->name.name = sc_name;
            sc_ref2->name.symbol = sym;
            sc_ref2->type = TYPE_BOOL;
            sc_ref2->shape = bshape;
            Statement *assign = new_statement(STATEMENT_ASSIGNMENT, expression->line, expression->column);
            assign->assignment.target = sc_ref2;
            assign->assignment.operator = OP_ASSIGN;
            assign->assignment.value = right;
            arena_list_push(&then_blk->block, assign);
            Statement *guard = new_statement(STATEMENT_IF, expression->line, expression->column);
            guard->if_statement.condition = guard_cond;
            guard->if_statement.then_branch = then_blk;
            arena_list_push(previous, guard);
            int line = expression->line;
            int col = expression->column;
            memset(expression, 0, sizeof *expression);
            expression->kind = EXPRESSION_NAME;
            expression->line = line;
            expression->column = col;
            expression->type = TYPE_BOOL;
            expression->shape = bshape;
            expression->name.name = sc_name;
            expression->name.symbol = sym;
        }
        return TYPE_BOOL;
    }
    bool is_equality = operator == OP_EQUAL || operator == OP_NOT_EQUAL;
    check_expression(checker, left);
    check_expression(checker, right);
    char_beside_integer(left, right);
    char_beside_integer(right, left);
    bool left_nil = left->type == TYPE_POINTER && left->shape == NULL;
    bool right_nil = right->type == TYPE_POINTER && right->shape == NULL;
    if (is_equality && ((is_interface_shape(left->shape) && right_nil) || (is_interface_shape(right->shape) && left_nil))) {
        Expression *iface_expr = is_interface_shape(left->shape) ? left : right;
        Expression *nil_side = is_interface_shape(left->shape) ? right : left;
        Expression *tid = new_expression(EXPRESSION_FIELD, iface_expr->line, iface_expr->column);
        tid->field.base = iface_expr;
        tid->field.name = "type_id";
        tid->field.field = LIST_AT(iface_expr->shape->structure->fields, Field, 1);
        tid->type = TYPE_LONG;
        tid->shape = new_shape(TYPE_LONG, iface_expr->line, iface_expr->column);
        nil_side->int_literal.value = 0;
        nil_side->int_literal.literal_type = TYPE_LONG;
        nil_side->type = TYPE_LONG;
        if (is_interface_shape(left->shape)) {
            expression->binary.left = tid;
        } else {
            expression->binary.right = tid;
        }
        expression->binary.operation = TYPE_LONG;
        return TYPE_BOOL;
    }
    if (is_equality && ((left->type == TYPE_STRING && right_nil) || (right->type == TYPE_STRING && left_nil))) {
        expression->binary.operation = TYPE_ULONG;
        return TYPE_BOOL;
    }
    if (is_address_value(left->type) || is_address_value(right->type)) {
        if (!is_equality || !pointers_compatible(left, right)) {
            compile_error(expression->line, expression->column, "%s on pointers needs == or != and two pointers to the same type, or null", context);
        }
        expression->binary.operation = TYPE_ULONG;
        return TYPE_BOOL;
    }
    if (is_equality && left->type == TYPE_BOOL && right->type == TYPE_BOOL) {
        expression->binary.operation = TYPE_BOOL;
        return TYPE_BOOL;
    }
    if (is_equality && is_text_operand(left) && is_text_operand(right)) {
        return rewrite_text_equality(checker, expression, left, right, operator == OP_NOT_EQUAL);
    }
    if (operator == OP_ADD && is_text_operand(left) && is_text_operand(right)) {
        return rewrite_text_concat(checker, expression, left, right);
    }
    bool is_bitwise = operator == OP_BIT_AND || operator == OP_BIT_OR || operator == OP_BIT_XOR;
    if (is_bitwise && left->type == TYPE_BOOL && right->type == TYPE_BOOL) {
        expression->binary.operation = TYPE_BOOL;
        return TYPE_BOOL;
    }
    require_numeric(left, context);
    require_numeric(right, context);
    bool needs_integers = operator == OP_REMAINDER || is_bitwise || operator == OP_SHIFT_LEFT || operator == OP_SHIFT_RIGHT;
    if (needs_integers && (!is_integer(left->type) || !is_integer(right->type))) {
        const Expression *wrong = is_integer(left->type) ? right : left;
        compile_error(wrong->line, wrong->column, "%s needs integers, not %s", context, type_with_article(wrong->type));
    }
    if (operator == OP_SHIFT_LEFT || operator == OP_SHIFT_RIGHT) {
        expression->binary.operation = promoted_type(left->type);
        return expression->binary.operation;
    }
    expression->binary.operation = operation_type(left, right, expression->line, expression->column, operator_text(operator));
    return operator >= OP_EQUAL && operator <= OP_GREATER_EQUAL ? TYPE_BOOL : expression->binary.operation;
}

static ValueType check_unary(Checker *checker, Expression *expression) {
    if (expression->unary.operator == OP_NOT) {
        check_condition(checker, expression->unary.operand, "'!'");
        return TYPE_BOOL;
    }
    ValueType type = check_expression(checker, expression->unary.operand);
    if (expression->unary.operator == OP_BIT_NOT) {
        if (!is_integer(type)) {
            compile_error(expression->line, expression->column, "'~' needs an integer, not %s", type_with_article(type));
        }
        return promoted_type(type);
    }
    require_numeric(expression->unary.operand, "'-'");
    return is_integer(type) && type_info(type)->size < 4 ? TYPE_INT : type;
}

static ValueType lower_string_slice_cast(Checker *checker, Expression *expression, const char *helper_name) {
    Expression *operand = expression->cast.operand;
    if (owned_string(operand->shape) || managed_array(operand->shape)) {
        hoist_owned_temporary(checker, operand);
    }
    Function *helper = text_helper_function(checker->program, helper_name);
    expression->kind = EXPRESSION_CALL;
    expression->call.name = helper->name;
    expression->call.target = helper;
    expression->call.callee = NULL;
    expression->call.arguments = (PointerList){0};
    arena_list_push(&expression->call.arguments, operand);
    expression->shape = helper->return_shape;
    expression->type = helper->return_type;
    if (checker->function != NULL) {
        checker->function->has_managed_values = true;
    }
    return helper->return_type;
}

static ValueType check_cast(Checker *checker, Expression *expression) {
    ValueType source = check_expression(checker, expression->cast.operand);
    resolve_shape(checker->program, expression->cast.shape);
    ValueType target = expression->cast.shape->kind;
    Expression *operand = expression->cast.operand;
    if (target == TYPE_ARRAY && expression->cast.shape->count < 0 && expression->cast.shape->element != NULL &&
        (expression->cast.shape->element->kind == TYPE_BYTE || expression->cast.shape->element->kind == TYPE_CHAR) &&
        (source == TYPE_STRING || owned_string(operand->shape))) {
        return lower_string_slice_cast(checker, expression,
                                       expression->cast.shape->element->kind == TYPE_BYTE ? "__rz_string_to_bytes" : "__rz_string_to_chars");
    }
    if (target == TYPE_STRING && owned_string(operand->shape)) {
        return lower_string_slice_cast(checker, expression, "__rz_clone_string");
    }
    if (target == TYPE_STRING && source == TYPE_ARRAY && operand->shape != NULL && operand->shape->element != NULL &&
        (operand->shape->element->kind == TYPE_BYTE || operand->shape->element->kind == TYPE_CHAR)) {
        return lower_string_slice_cast(checker, expression,
                                       operand->shape->element->kind == TYPE_BYTE ? "__rz_bytes_to_string" : "__rz_chars_to_string");
    }
    if (pointer_mode(expression->cast.shape) != POINTER_RAW || pointer_mode(operand->shape) != POINTER_RAW) {
        compile_error(expression->line, expression->column, "managed pointers cannot be cast");
    }
    expression->cast.target = target;
    if (expression->cast.shape->enumeration != NULL) {
        expression->shape = expression->cast.shape;
    }
    if (target == TYPE_POINTER) {
        expression->shape = expression->cast.shape;
    }
    if (target == TYPE_FUNCTION) {
        expression->shape = expression->cast.shape;
    }
#ifdef RAZUM_NATIVE_FRONTEND
    bool allowed = rzc_cast_value(CHECK_SCALAR_TYPES, source, target);
#else
    bool is_address = is_address_value(source) || source == TYPE_STRING;
    bool allowed = (source == target && target != TYPE_FUNCTION) || (is_numeric(source) && is_numeric(target)) ||
                   (target == TYPE_FUNCTION && (is_address || is_integer(source))) ||
                   (source == TYPE_BOOL && is_integer(target)) || (is_integer(source) && target == TYPE_BOOL) ||
                   (target == TYPE_POINTER && (is_address || is_integer(source))) || (is_address && is_integer(target)) ||
                   (target == TYPE_STRING && source == TYPE_POINTER);
#endif
    if (!allowed) {
        compile_error(expression->line, expression->column, "%s cannot be converted to %s", type_with_article(source), type_name(target));
    }
    return target;
}

static ValueType literal_type(const Expression *expression) {
    if (expression->int_literal.literal_type != TYPE_UNKNOWN) {
        return expression->int_literal.literal_type;
    }
    if (expression->int_literal.too_large) {
        return TYPE_ULONG;
    }
    int64_t value = expression->int_literal.value;
    return value >= INT32_MIN && value <= INT32_MAX ? TYPE_INT : TYPE_LONG;
}

ValueType check_any_expression(Checker *checker, Expression *expression) {
    switch (expression->kind) {
        case EXPRESSION_INT:
            expression->type = literal_type(expression);
            break;
        case EXPRESSION_DOUBLE:
            expression->type = TYPE_DOUBLE;
            break;
        case EXPRESSION_STRING:
            expression->type = TYPE_STRING;
            break;
        case EXPRESSION_NAME: {
            Symbol *symbol = scopes_find(&checker->scopes, expression->name.name);
            if (symbol != NULL && symbol->kind == SYMBOL_GLOBAL) {
                symbol->is_used = true;
            }
            if (symbol != NULL && symbol->is_const) {
                if (symbol->constant == NULL) {
                    resolve_global_constant(checker->program, symbol->global);
                }
                int line = expression->line;
                int column = expression->column;
                *expression = *symbol->constant;
                expression->line = line;
                expression->column = column;
                if (symbol->type == TYPE_FLOAT) {
                    Expression *literal = new_expression(EXPRESSION_DOUBLE, line, column);
                    *literal = *expression;
                    expression->kind = EXPRESSION_CAST;
                    expression->cast.target = TYPE_FLOAT;
                    expression->cast.shape = (Shape *)symbol->shape;
                    expression->cast.operand = literal;
                }
                return check_any_expression(checker, expression);
            }
            Function *function = symbol == NULL ? find_function(checker->program, expression->name.name) : NULL;
            if (function != NULL) {
                if (function->result == RESULT_PENDING || function->result == RESULT_INFERRED_BODY) {
                    infer_function_result(checker->program, function, expression->line, expression->column);
                }
                if (function->managed_signature) {
                    compile_error(expression->line, expression->column, "a function with managed pointers must be called directly");
                }
                expression->kind = EXPRESSION_FUNCTION;
                expression->function_value = function;
                function->address_taken = true;
                function->is_referenced = true;
                enqueue_library_check(checker->program, function);
                if ((checker->program->cpu == TARGET_CPU_ARM64 || checker->program->cpu == TARGET_CPU_RISCV64
#ifdef RAZUM_LINUX32_ENCODER
                     || linux32_cpu(checker->program->cpu)
#endif
                    ) && !checker->program->native_text) {
                    checker->program->native_text = linux_text_replacement(function) != NULL;
                }
                expression->shape = function_shape(function, expression->line, expression->column);
                expression->type = TYPE_FUNCTION;
                break;
            }
            expression->name.symbol = scopes_lookup(&checker->scopes, expression->name.name, expression->line, expression->column);
            if (checker->go_scope_borrows != NULL && checker->go_scope_borrows->count > 0) {
                check_go_scope_parent_access(checker, expression->name.symbol, false, expression->line, expression->column);
            }
            expression->type = expression->name.symbol->type;
            expression->shape = expression->name.symbol->shape;
            break;
        }
        case EXPRESSION_FUNCTION:
            if (expression->is_func_literal) {
                expression->type = check_func_literal(checker, expression);
                break;
            }
            expression->type = TYPE_FUNCTION;
            break;
        case EXPRESSION_CALL:
            expression->type = check_call(checker, expression);
            break;
        case EXPRESSION_UNARY:
            if (expression->is_try) {
                expression->type = check_try(checker, expression);
                break;
            }
            expression->type = check_unary(checker, expression);
            break;
        case EXPRESSION_BINARY:
            expression->type = check_binary(checker, expression);
            break;
        case EXPRESSION_CAST:
            expression->type = check_cast(checker, expression);
            break;
        case EXPRESSION_INDEX:
            expression->type = check_index(checker, expression);
            break;
        case EXPRESSION_FIELD:
            expression->type = check_field(checker, expression);
            break;
        case EXPRESSION_CONDITIONAL:
            expression->type = check_conditional(checker, expression);
            break;
        case EXPRESSION_ADDRESS:
            expression->type = check_address(checker, expression);
            break;
        case EXPRESSION_DEREF:
            expression->type = check_deref(checker, expression);
            break;
        case EXPRESSION_NEW:
            expression->type = check_new(checker, expression);
            break;
        case EXPRESSION_SIZEOF:
            expression->type = check_sizeof(checker, expression);
            break;
        case EXPRESSION_TYPE_ASSERT:
            expression->type = check_type_assert(checker, expression);
            break;
        case EXPRESSION_LIST:
            if (expression->is_format) {
                expression->type = lower_format_value(checker, expression);
                break;
            }
            if (expression->shape != NULL && expression->shape->kind == TYPE_ARRAY && expression->shape->count < 0) {
                expression->type = check_slice_literal(checker, expression);
                break;
            }
            if (expression->shape != NULL && expression->shape->kind == TYPE_STRUCT) {
                expression->type = check_struct_literal_expr(checker, expression);
                break;
            }
            compile_error(expression->line, expression->column, "a { } list can only give the first value of an array or struct");
    }
    return expression->type;
}

ValueType check_expression(Checker *checker, Expression *expression) {
    ValueType type = check_any_expression(checker, expression);
    if (type == TYPE_VOID) {
        compile_error(expression->line, expression->column, "'%s' is void, so it has no value to use", expression->call.name);
    }
    return type;
}
