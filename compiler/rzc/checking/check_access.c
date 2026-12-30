#include "checking/checking.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/suggest.h"

static bool is_os_args(const Expression *expression) {
    return expression != NULL && expression->kind == EXPRESSION_FIELD &&
           expression->field.base != NULL && expression->field.base->kind == EXPRESSION_NAME &&
           strcmp(expression->field.base->name.name, "os") == 0 &&
           strcmp(expression->field.name, "Args") == 0;
}

ValueType check_index(Checker *checker, Expression *expression) {
    Expression *base = expression->index.base;
    Expression *index = expression->index.index;
    if (is_os_args(base) && scopes_find(&checker->scopes, "os") == NULL &&
        find_function(checker->program, "__os_arg_at") != NULL) {
        checker->program->uses_os_args = true;
        expression->kind = EXPRESSION_CALL;
        memset(&expression->call, 0, sizeof expression->call);
        expression->call.name = "__os_arg_at";
        arena_list_push(&expression->call.arguments, index);
        return check_call(checker, expression);
    }
    ValueType base_type = check_any_expression(checker, base);
    if (base_type != TYPE_ARRAY && base_type != TYPE_STRING && (base_type != TYPE_POINTER || base->shape == NULL)) {
        compile_error(expression->line, expression->column, "[ ] needs an array, a pointer or a string, but this is %s", type_with_article(base->type));
    }
    if (base_type == TYPE_ARRAY && base->shape->map_keys != NULL && !expression->index.map_index_lowered) {
        check_map_index(checker, expression);
        index = expression->index.index;
    }
    ValueType index_type = check_expression(checker, index);
    if (!is_integer(index_type)) {
        compile_error(index->line, index->column, "an array index must be an integer, not %s", type_with_article(index_type));
    }
    if (base_type == TYPE_ARRAY && base->shape->count < 0 && base->kind != EXPRESSION_NAME &&
        !(base->kind == EXPRESSION_FIELD && managed_array(base->shape))) {
        compile_error(base->line, base->column, "bind the array before indexing it");
    }
    expression->index.needs_bounds_check = base_type == TYPE_ARRAY;
    if (base_type == TYPE_POINTER) {
        if (pointer_mode(base->shape) != POINTER_RAW) {
            compile_error(expression->line, expression->column, "a managed pointer addresses one value; use * or a field");
        }
        expression->shape = base->shape->element;
        return expression->shape->kind;
    }
    if (base_type == TYPE_STRING) {
        static const Shape CHARACTER = {.kind = TYPE_CHAR};
        expression->shape = &CHARACTER;
        return TYPE_CHAR;
    }
    int count = base->shape->count;
    if (count > 0) {
        const Expression *value = index->kind == EXPRESSION_INT ? index : try_fold_integer(index);
        if (value != NULL && value->kind == EXPRESSION_INT) {
            if (value->int_literal.too_large || (uint64_t)value->int_literal.value >= (uint64_t)count) {
                char offset[32];
                if (type_info(index_type)->is_signed) {
                    snprintf(offset, sizeof offset, "%" PRId64, value->int_literal.value);
                } else {
                    snprintf(offset, sizeof offset, "%" PRIu64, (uint64_t)value->int_literal.value);
                }
                compile_error(index->line, index->column, "index %s is outside an array of %d elements (0 to %d)",
                              offset, count, count - 1);
            }
            expression->index.needs_bounds_check = false;
        }
    }
    expression->shape = base->shape->element;
    return expression->shape->kind;
}

static ValueType enum_member(Expression *expression, const EnumType *enumeration) {
    const char *name = expression->field.name;
    const EnumMember *member = find_declaration(&enumeration->member_names, &enumeration->members, offsetof(EnumMember, name), name);
    if (member != NULL) {
        expression->kind = EXPRESSION_INT;
        expression->int_literal.value = member->value;
        expression->int_literal.too_large = false;
        expression->int_literal.literal_type = TYPE_INT;
        expression->int_literal.from_constant = false;
        expression->shape = enumeration->shape;
        return TYPE_INT;
    }
    Suggestion suggest;
    suggest_init(&suggest, name);
    for (int i = 0; i < enumeration->members.count; i++) {
        suggest_consider(&suggest, name, LIST_AT(enumeration->members, EnumMember, i)->name);
    }
    if (suggest.best != NULL) {
        compile_error(expression->line, expression->column, "enum '%s' has no member '%s'; did you mean '%s'?",
                      enumeration->name, name, suggest.best);
    }
    compile_error(expression->line, expression->column, "enum '%s' has no member '%s'", enumeration->name, name);
}

ValueType check_field(Checker *checker, Expression *expression) {
    Expression *base = expression->field.base;
    const char *name = expression->field.name;
    if (try_check_tagged_unit_variant(checker, expression)) {
        return TYPE_STRUCT;
    }
    if (strcmp(name, "length") == 0 && is_os_args(base) &&
        scopes_find(&checker->scopes, "os") == NULL &&
        find_global(checker->program, "__os_args_len") != NULL) {
        checker->program->uses_os_args = true;
        expression->kind = EXPRESSION_NAME;
        expression->name.name = "__os_args_len";
        expression->name.symbol = NULL;
        expression->name.moves_owner = false;
        return check_any_expression(checker, expression);
    }
    if (base->kind == EXPRESSION_NAME && scopes_find(&checker->scopes, base->name.name) == NULL) {
        const EnumType *enumeration = find_enum(checker->program, base->name.name);
        if (enumeration != NULL) {
            if (enumeration->source_path != NULL) {
                for (int i = 0; i < checker->program->imports.count; i++) {
                    Import *imp = LIST_AT(checker->program->imports, Import, i);
                    if (imp->resolved_prefix != NULL &&
                        strncmp(enumeration->source_path, imp->resolved_prefix, strlen(imp->resolved_prefix)) == 0) {
                        imp->is_used = true;
                    }
                }
            }
            return enum_member(expression, enumeration);
        }
        size_t size = strlen(base->name.name) + strlen(name) + 3;
        char *mangled = arena_alloc(size);
        snprintf(mangled, size, "%s__%s", base->name.name, name);
        if (find_global(checker->program, mangled) != NULL) {
            expression->kind = EXPRESSION_NAME;
            expression->name.name = mangled;
            expression->name.symbol = NULL;
            expression->name.moves_owner = false;
            return check_any_expression(checker, expression);
        }
    }
    ValueType base_type = check_any_expression(checker, base);
    if (base_type == TYPE_STRING && strcmp(name, "length") == 0) {
        if (base->kind == EXPRESSION_STRING) {
            expression->kind = EXPRESSION_INT;
            expression->int_literal.value = (int64_t)base->string.length;
            expression->int_literal.too_large = false;
            expression->int_literal.literal_type = TYPE_INT;
            expression->int_literal.from_constant = false;
            expression->shape = NULL;
            return TYPE_INT;
        }
        Function *target = text_helper_function(checker->program, "__rz_string_length");
        expression->kind = EXPRESSION_CALL;
        expression->type = TYPE_INT;
        expression->shape = target->return_shape;
        memset(&expression->call, 0, sizeof expression->call);
        expression->call.name = target->name;
        expression->call.target = target;
        arena_list_push(&expression->call.arguments, base);
        return TYPE_INT;
    }
    if (base_type == TYPE_ARRAY && strcmp(name, "length") == 0) {
        if (base->shape->count < 0 && base->kind != EXPRESSION_NAME &&
            !(base->kind == EXPRESSION_FIELD && managed_array(base->shape))) {
            compile_error(base->line, base->column, "bind the array before reading its length");
        }
        expression->field.is_length = true;
        return TYPE_INT;
    }
    if (base_type == TYPE_ARRAY && rewrite_end_element(expression)) {
        return check_index(checker, expression);
    }
    bool through_pointer = base_type == TYPE_POINTER && base->shape != NULL && base->shape->element->kind == TYPE_STRUCT;
    if (base_type != TYPE_STRUCT && !through_pointer) {
        compile_error(expression->line, expression->column, "'.%s' needs a struct%s, but this is %s", name,
                      strcmp(name, "length") == 0 ? " or an array" : "", type_with_article(base_type));
    }
    const StructType *structure = through_pointer ? base->shape->element->structure : base->shape->structure;
    if (structure->has_owned_fields && checker->function != NULL) {
        checker->function->has_managed_values = true;
        if (through_pointer && pointer_mode(base->shape) == POINTER_RAW) {
            compile_error(base->line, base->column, "access a struct with owned fields through a checked borrow");
        }
    }
    const Field *field = find_declaration(&structure->field_names, &structure->fields, offsetof(Field, name), name);
    if (field != NULL) {
        expression->field.field = field;
        expression->shape = field->shape;
        return field->shape->kind;
    }
    Suggestion suggest;
    suggest_init(&suggest, name);
    for (int i = 0; i < structure->fields.count; i++) {
        suggest_consider(&suggest, name, LIST_AT(structure->fields, Field, i)->name);
    }
    if (suggest.best != NULL) {
        compile_error(expression->line, expression->column, "struct '%s' has no field '%s'; did you mean '%s'?",
                      structure->name, name, suggest.best);
    }
    compile_error(expression->line, expression->column, "struct '%s' has no field '%s'", structure->name, name);
}
