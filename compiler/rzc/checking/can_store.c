#include "checking/checking.h"
#include "syntax/native_scalar.h"

bool literal_fits(const Expression *value, ValueType target) {
#ifdef RAZUM_NATIVE_FRONTEND
    CheckScalarOperand operand = scalar_operand(value);
    return rzc_scalar_literal_fits(CHECK_SCALAR_TYPES, &operand, target);
#else
    if (value->kind == EXPRESSION_DOUBLE) {
        return target == TYPE_FLOAT;
    }
    if (value->kind != EXPRESSION_INT || !is_integer(target) || target == TYPE_CHAR) {
        return false;
    }
    ValueType literal = value->int_literal.literal_type;
    bool is_constant_integer = value->int_literal.from_constant && is_integer(literal) && literal != TYPE_CHAR;
    if (literal != TYPE_UNKNOWN && !is_constant_integer) {
        return false;
    }
    if (value->int_literal.too_large) {
        return target == TYPE_ULONG;
    }
    int64_t number = value->int_literal.value;
    const TypeInfo *info = type_info(target);
    if (info->size == 8) {
        return info->is_signed || number >= 0;
    }
    int bits = 8 * info->size;
    if (!info->is_signed) {
        return number >= 0 && number < ((int64_t)1 << bits);
    }
    return number >= -((int64_t)1 << (bits - 1)) && number < ((int64_t)1 << (bits - 1));
#endif
}

#ifdef RAZUM_NATIVE_FRONTEND
_Static_assert(TYPE_STRING == 14 && POINTER_RAW == 0 && POINTER_OWNED == 1 && POINTER_SHARED == 2 && POINTER_EXCLUSIVE == 3,
               "checker storage compatibility tags");

CheckStoreValue store_value(const Expression *value) {
    return (CheckStoreValue){
        .scalar = scalar_operand(value),
        .shape = (CheckTypeShape *)value->shape,
        .named = value->kind == EXPRESSION_NAME,
        .field = value->kind == EXPRESSION_FIELD,
        .address = value->kind == EXPRESSION_ADDRESS,
        .allocated = value->kind == EXPRESSION_NEW,
        .allocation_array = value->kind == EXPRESSION_NEW && value->allocation.count != NULL,
        .returned_view = value->kind == EXPRESSION_CALL &&
                         (value->call.is_slice || (value->call.target != NULL && value->call.target->borrow_source != 0)),
    };
}

bool can_store_shape(const Shape *target, const Expression *value) {
    CheckStoreValue operands = store_value(value);
    return rzc_store_shape(CHECK_SCALAR_TYPES, (CheckTypeShape *)target, &operands);
}

bool can_store(ValueType target, const Expression *value) {
    NativeCanStoreScalarRequest req = {
        .target_type = (int32_t)target,
        .value_type = (int32_t)value->type,
        .literal_type = value->kind == EXPRESSION_INT ? (int32_t)value->int_literal.literal_type : TYPE_UNKNOWN,
        .is_int_lit = value->kind == EXPRESSION_INT ? 1 : 0,
        .is_double_lit = value->kind == EXPRESSION_DOUBLE ? 1 : 0,
        .from_constant = (value->kind == EXPRESSION_INT && value->int_literal.from_constant) ? 1 : 0,
        .too_large = (value->kind == EXPRESSION_INT && value->int_literal.too_large) ? 1 : 0,
        .value_is_char_array = (value->type == TYPE_ARRAY && value->shape != NULL &&
                                value->shape->element != NULL && value->shape->element->kind == TYPE_CHAR) ? 1 : 0,
        .value_int = value->kind == EXPRESSION_INT ? value->int_literal.value : 0,
    };
    return rzc_check_can_store_scalar(&req) != 0;
}
#else
static bool is_char_array(const Expression *value) {
    return value->type == TYPE_ARRAY && value->shape->element->kind == TYPE_CHAR;
}

static bool points_to(const Shape *pointer, ValueType element) {
    return pointer != NULL && pointer->element != NULL && pointer->element->kind == element;
}

bool can_store_shape(const Shape *target, const Expression *value) {
    PointerMode wanted_mode = pointer_mode(target);
    PointerMode value_mode = pointer_mode(value->shape);
    if (managed_array(target)) {
        if (value->shape == NULL || value->shape->element == NULL || !same_shape(target->element, value->shape->element)) {
            return false;
        }
        if (wanted_mode == POINTER_OWNED) {
            if (target->count == OWNED_STRING_COUNT) {
                return value->type == TYPE_ARRAY && value_mode == POINTER_OWNED && value->shape->count == OWNED_STRING_COUNT;
            }
            return (value->type == TYPE_ARRAY && value_mode == POINTER_OWNED && value->shape->count != OWNED_STRING_COUNT) ||
                   (value->kind == EXPRESSION_NEW && value->allocation.count != NULL);
        }
        bool returns_view = value->kind == EXPRESSION_CALL &&
                            (value->call.is_slice || (value->call.target != NULL && value->call.target->borrow_source != 0));
        bool owned_field = value->kind == EXPRESSION_FIELD && value_mode == POINTER_OWNED;
        return value->type == TYPE_ARRAY && (value->kind == EXPRESSION_NAME || owned_field || returns_view) &&
               (wanted_mode == POINTER_SHARED || (value_mode != POINTER_SHARED && value->shape->count != OWNED_STRING_COUNT));
    }
    if (wanted_mode != POINTER_RAW) {
        if (value->type != TYPE_POINTER || value->shape == NULL || !same_shape(target->element, value->shape->element)) {
            return false;
        }
        if (wanted_mode == POINTER_OWNED) {
            return value_mode == POINTER_OWNED || (value->kind == EXPRESSION_NEW && value->allocation.count == NULL);
        }
        return value->kind == EXPRESSION_ADDRESS || value_mode == wanted_mode ||
               (wanted_mode == POINTER_SHARED && value_mode == POINTER_EXCLUSIVE);
    }
    if (value_mode != POINTER_RAW) {
        return target->kind == TYPE_STRING &&
               (owned_string(value->shape) ||
                (managed_array(value->shape) && value->shape->element != NULL && value->shape->element->kind == TYPE_CHAR));
    }
    if (target->enumeration != NULL) {
        return value->type == TYPE_INT && value->shape != NULL && value->shape->enumeration == target->enumeration;
    }
    if (target->kind == TYPE_FUNCTION) {
        bool is_null = value->type == TYPE_POINTER && value->shape == NULL;
        return is_null || (value->type == TYPE_FUNCTION && same_shape(value->shape, target));
    }
    if (value->type == TYPE_FUNCTION) {
        return false;
    }
    if (target->kind == TYPE_POINTER) {
        if (value->type == TYPE_POINTER) {
            return value->shape == NULL || same_shape(value->shape->element, target->element);
        }
        if (value->type == TYPE_ARRAY) {
            return same_shape(value->shape->element, target->element);
        }
        return value->type == TYPE_STRING && target->element->kind == TYPE_CHAR;
    }
    if (target->kind == TYPE_STRING && value->type == TYPE_POINTER) {
        return value->shape == NULL || points_to(value->shape, TYPE_CHAR);
    }
    if (value->type == TYPE_POINTER) {
        return false;
    }
    return can_store(target->kind, value);
}

bool can_store(ValueType target, const Expression *value) {
    if (is_aggregate(value->type)) {
        return target == TYPE_STRING && is_char_array(value);
    }
    return widens(value->type, target) || literal_fits(value, target);
}
#endif
