#include "checking/checking.h"
#include "checking/reference_lifetime.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/suggest.h"

static const char *print_function_name(ValueType type, bool line_end) {
    switch (type) {
        case TYPE_BOOL: return line_end ? "print_bool" : "write_bool";
        case TYPE_CHAR: return line_end ? "print_char" : "write_char";
        case TYPE_ULONG: return line_end ? "print_ulong" : "write_ulong";
        case TYPE_STRING: return line_end ? "print_string" : "write_formatted_text";
        case TYPE_FLOAT: return line_end ? "print_float" : "write_float";
        case TYPE_DOUBLE: return line_end ? "print_double" : "write_double";
        default: return line_end ? "print_long" : "write_long";
    }
}

static ValueType check_print(Checker *checker, Expression *call, bool line_end, bool interpolated) {
    const char *name = call->call.name;
    if (call->call.arguments.count == 0) {
        if (!line_end) {
            call->call.is_print_sequence = true;
            return TYPE_VOID;
        }
        Expression *empty = new_expression(EXPRESSION_STRING, call->line, call->column);
        empty->string.bytes = "";
        arena_list_push(&call->call.arguments, empty);
    }
    if (call->call.arguments.count > 1) {
        if (interpolated) {
            compile_error(call->line, call->column, "an interpolation needs a single value");
        }
        PointerList original = call->call.arguments;
        call->call.arguments = (PointerList){0};
        call->call.is_print_sequence = true;
        for (int index = 0; index < original.count; index++) {
            if (index > 0) {
                Expression *space = new_expression(EXPRESSION_STRING, call->line, call->column);
                space->string.bytes = " ";
                space->string.length = 1;
                Expression *sep = new_expression(EXPRESSION_CALL, call->line, call->column);
                sep->call.name = name;
                arena_list_push(&sep->call.arguments, space);
                sep->type = check_print(checker, sep, false, true);
                arena_list_push(&call->call.arguments, sep);
            }
            Expression *value = LIST_AT(original, Expression, index);
            Expression *part = new_expression(EXPRESSION_CALL, value->line, value->column);
            part->call.name = name;
            arena_list_push(&part->call.arguments, value);
            part->type = check_print(checker, part, line_end && index + 1 == original.count, false);
            arena_list_push(&call->call.arguments, part);
        }
        return TYPE_VOID;
    }
    Expression *argument = LIST_AT(call->call.arguments, Expression, 0);
    if (argument->is_format) {
        if (interpolated) {
            compile_error(argument->line, argument->column, "an interpolation needs a value");
        }
        call->call.arguments = (PointerList){0};
        call->call.is_print_sequence = true;
        for (int index = 0; index < argument->list.count; index++) {
            Expression *value = LIST_AT(argument->list, Expression, index);
            Expression *part = new_expression(EXPRESSION_CALL, value->line, value->column);
            part->call.name = name;
            arena_list_push(&part->call.arguments, value);
            part->type = check_print(checker, part, line_end && index + 1 == argument->list.count, true);
            arena_list_push(&call->call.arguments, part);
        }
        return TYPE_VOID;
    }
    ValueType type = check_expression(checker, argument);
    bool checked_text = managed_array(argument->shape) && argument->shape->element->kind == TYPE_CHAR;
    if (checked_text) {
        hoist_owned_temporary(checker, argument);
        type = TYPE_STRING;
    } else if (type == TYPE_ARRAY && can_store(TYPE_STRING, argument)) {
        type = TYPE_STRING;
    } else if (type == TYPE_POINTER && can_store(TYPE_STRING, argument)) {
        type = TYPE_STRING;
    } else if (is_aggregate(type)) {
        compile_error(argument->line, argument->column, "%s takes one value, not %s; print its elements or fields one by one",
                      name, describe_shape(argument->shape));
    } else if (type == TYPE_POINTER) {
        if (argument->shape != NULL && argument->shape->element->kind == TYPE_CHAR) {
            type = TYPE_STRING;
        } else {
            compile_error(argument->line, argument->column, "print a pointer's address as a number: %s(u64(p))", name);
        }
    }
    const char *output = checked_text ? (line_end ? "print_chars" : "write_chars") :
                         interpolated && type == TYPE_STRING && !line_end ? "write_string" : print_function_name(type, line_end);
    Function *target = find_function(checker->program, output);
    if (target == NULL) {
        compile_error(call->line, call->column, "%s needs 'import stdio' at the top of the file", name);
    }
    call->call.target = target;
    enqueue_library_check(checker->program, target);
    call->call.is_print = true;
    checker->program->native_stdio |= target->is_library &&
                                     (is_floating(type) || (!line_end && !interpolated && type == TYPE_STRING && !checked_text));
    if (checked_text && checker->function != NULL) {
        checker->function->has_managed_values = true;
    }
    return TYPE_VOID;
}

static void reject_readonly_borrow(const Expression *argument) {
    ReferencePlace place = reference_place(argument);
    if (place.symbol != NULL && place.symbol->is_readonly) {
        compile_error(argument->line, argument->column, "cannot pass localconst '%s' by mutable reference", place.symbol->name);
    }
}

static void check_aggregate_argument(const Expression *argument, const Parameter *parameter, const Function *function, int index) {
    const Shape *wanted = parameter->shape;
    const Shape *given = argument->shape;
    bool is_nil_slice = wanted->kind == TYPE_ARRAY && wanted->count < 0 && argument->type == TYPE_POINTER && given == NULL;
    bool is_place = argument->kind == EXPRESSION_NAME || argument->kind == EXPRESSION_INDEX ||
                    argument->kind == EXPRESSION_FIELD || argument->kind == EXPRESSION_DEREF;
    bool through_pointer = wanted->kind == TYPE_STRUCT && argument->type == TYPE_POINTER && given != NULL && same_shape(given->element, wanted);
    bool fits = is_nil_slice || through_pointer ||
                (is_place && is_aggregate(argument->type) &&
                 (wanted->kind == TYPE_ARRAY ? given->kind == TYPE_ARRAY && same_shape(given->element, wanted->element)
                                             : same_shape(given, wanted)));
    if (!fits) {
        compile_error(argument->line, argument->column, "argument %d of '%s' must be %s, not %s", index + 1, function->name,
                      describe_shape(wanted), is_aggregate(argument->type) ? describe_shape(given) : type_with_article(argument->type));
    }
}

static ValueType check_panic(Checker *checker, Expression *call) {
    if (call->call.arguments.count > 1) {
        compile_error(call->line, call->column, "panic takes at most one argument, not %d", call->call.arguments.count);
    }
    if (call->call.arguments.count == 0) {
        Expression *fallback = new_expression(EXPRESSION_STRING, call->line, call->column);
        fallback->string.bytes = "panic";
        fallback->string.length = 5;
        fallback->type = TYPE_STRING;
        arena_list_push(&call->call.arguments, fallback);
    } else {
        Expression *argument = LIST_AT(call->call.arguments, Expression, 0);
        ValueType type = check_expression(checker, argument);
        if (managed_array(argument->shape) && argument->shape->element->kind == TYPE_CHAR) {
            hoist_owned_temporary(checker, argument);
            if (checker->function != NULL) {
                checker->function->has_managed_values = true;
            }
        } else if (type != TYPE_STRING &&
                   !(type == TYPE_POINTER && (argument->shape == NULL || argument->shape->element->kind == TYPE_CHAR)) &&
                   !(type == TYPE_ARRAY && argument->shape != NULL && argument->shape->element->kind == TYPE_CHAR)) {
            compile_error(argument->line, argument->column, "panic needs a string or error, not %s", type_with_article(type));
        }
    }
    Function *target = panic_helper_function(checker->program, "__rz_panic");
    call->call.name = target->name;
    call->call.target = target;
    call->shape = target->return_shape;
    return TYPE_VOID;
}

static ValueType check_free(Checker *checker, Expression *call) {
    if (call->call.arguments.count != 1) {
        compile_error(call->line, call->column, "free takes exactly one pointer, not %d arguments", call->call.arguments.count);
    }
    Expression *argument = LIST_AT(call->call.arguments, Expression, 0);
    if (check_expression(checker, argument) != TYPE_POINTER) {
        compile_error(argument->line, argument->column, "free needs a pointer from new, not %s", type_with_article(argument->type));
    }
    if (pointer_mode(argument->shape) != POINTER_RAW) {
        compile_error(argument->line, argument->column, "managed allocations are released automatically");
    }
    call->call.is_free = true;
    if (checker->function != NULL) {
        checker->function->uses_free = true;
    }
    return TYPE_VOID;
}

static ValueType check_indirect_call(Checker *checker, Expression *call) {
    Expression *callee = call->call.callee;
    if (check_expression(checker, callee) != TYPE_FUNCTION || callee->shape == NULL) {
        compile_error(call->line, call->column, "only functions can be called, but this is %s", type_with_article(callee->type));
    }
    const Shape *signature = callee->shape;
    if (call->call.arguments.count != signature->parameters.count) {
        compile_error(call->line, call->column, "%s takes %d argument(s), not %d", describe_shape(signature),
                      signature->parameters.count, call->call.arguments.count);
    }
    for (int index = 0; index < call->call.arguments.count; index++) {
        Expression *argument = LIST_AT(call->call.arguments, Expression, index);
        const Shape *parameter = LIST_AT(signature->parameters, Shape, index);
        check_expression(checker, argument);
        store_text_as_char(parameter, argument);
        if (parameter->kind == TYPE_STRING && owned_string(argument->shape)) {
            hoist_owned_temporary(checker, argument);
        } else if (managed_array(parameter) && pointer_mode(parameter) == POINTER_SHARED) {
            hoist_owned_temporary(checker, argument);
        }
        bool through_pointer = parameter->kind == TYPE_STRUCT && argument->type == TYPE_POINTER && argument->shape != NULL &&
                               same_shape(argument->shape->element, parameter);
        bool by_reference = parameter->kind == TYPE_STRUCT && argument->type == TYPE_STRUCT && same_shape(argument->shape, parameter);
        bool is_place = argument->kind == EXPRESSION_NAME || argument->kind == EXPRESSION_INDEX ||
                    argument->kind == EXPRESSION_FIELD || argument->kind == EXPRESSION_DEREF;
        bool by_array = parameter->kind == TYPE_ARRAY &&
                        ((parameter->count < 0 && argument->type == TYPE_POINTER && argument->shape == NULL) ||
                         (is_place && argument->type == TYPE_ARRAY &&
                          !managed_array(argument->shape) &&
                          same_shape(argument->shape->element, parameter->element)));
        if (!through_pointer && !by_reference && !by_array && !can_store_shape(parameter, argument)) {
            compile_error(argument->line, argument->column, "argument %d must be %s, not %s", index + 1, describe_shape(parameter),
                          argument->shape != NULL && argument->type != TYPE_POINTER ? describe_shape(argument->shape) : type_with_article(argument->type));
        }
        if (by_reference || by_array || (parameter->kind == TYPE_POINTER && argument->type == TYPE_ARRAY)) {
            reject_readonly_borrow(argument);
            expose_reference_place(argument);
        }
    }
    call->shape = signature->result;
    return signature->result->kind;
}

static bool has_stdio_import(const Program *program) {
    for (int i = 0; i < program->imports.count; i++) {
        const Import *imp = LIST_AT(program->imports, Import, i);
        if (imp->source_path != NULL && strncmp(imp->source_path, "<rzc>/", 6) == 0) {
            continue;
        }
        if (strcmp(imp->name, "stdio") == 0 || strcmp(imp->name, "fmt") == 0) {
            return true;
        }
    }
    return false;
}

bool rewrite_package_call(Checker *checker, Expression *call) {
    Expression *callee = call->call.callee;
    if (callee == NULL || callee->kind != EXPRESSION_FIELD ||
        callee->field.base == NULL || callee->field.base->kind != EXPRESSION_NAME) {
        return false;
    }
    const char *pkg = callee->field.base->name.name;
    const char *member = callee->field.name;
    if (scopes_find(&checker->scopes, pkg) != NULL || find_enum(checker->program, pkg) != NULL) {
        return false;
    }
    bool is_fmt_or_stdio = strcmp(pkg, "fmt") == 0 || strcmp(pkg, "stdio") == 0;
    if (is_fmt_or_stdio && has_stdio_import(checker->program)) {
        if (strcmp(member, "Println") == 0 || strcmp(member, "Print") == 0) {
            checker->program->uses_fmt = true;
            checker->program->uses_stdio = true;
            call->call.callee = NULL;
            call->call.name = strcmp(member, "Println") == 0 ? "print" : "printf";
            return true;
        }
        if (strcmp(member, "Eprintln") == 0 || strcmp(member, "Eprint") == 0 || strcmp(member, "Sprintf") == 0) {
            checker->program->uses_fmt = true;
            checker->program->uses_stdio = true;
            call->call.callee = NULL;
            call->call.name = strcmp(member, "Eprintln") == 0 ? "stdio__Eprintln"
                            : strcmp(member, "Eprint") == 0 ? "stdio__Eprint" : "stdio__Sprintf";
            return true;
        }
    }
    size_t size = strlen(pkg) + strlen(member) + 3;
    char *mangled = arena_alloc(size);
    snprintf(mangled, size, "%s__%s", pkg, member);
    if (find_function(checker->program, mangled) == NULL) {
        Function *direct = find_function(checker->program, member);
        if (direct != NULL && direct->source_path != NULL) {
            for (int i = 0; i < checker->program->imports.count; i++) {
                const Import *imp = LIST_AT(checker->program->imports, Import, i);
                if (imp->name != NULL && imp->resolved_prefix != NULL &&
                    strcmp(imp->name, pkg) == 0 &&
                    strncmp(direct->source_path, imp->resolved_prefix, strlen(imp->resolved_prefix)) == 0) {
                    call->call.callee = NULL;
                    call->call.name = member;
                    return true;
                }
            }
        }
        if (is_fmt_or_stdio && has_stdio_import(checker->program)) {
            Suggestion suggest;
            suggest_init(&suggest, member);
            suggest_consider(&suggest, member, "Println");
            suggest_consider(&suggest, member, "Print");
            suggest_consider(&suggest, member, "Eprintln");
            suggest_consider(&suggest, member, "Eprint");
            suggest_consider(&suggest, member, "Sprintf");
            if (suggest.best != NULL) {
                compile_error(call->line, call->column, "package '%s' has no function '%s'; did you mean '%s.%s'?",
                              pkg, member, pkg, suggest.best);
            }
            compile_error(call->line, call->column, "package '%s' has no function '%s'", pkg, member);
        }
        size_t prefix_len = strlen(pkg) + 2;
        char *prefix = arena_alloc(prefix_len + 1);
        snprintf(prefix, prefix_len + 1, "%s__", pkg);
        bool has_pkg = false;
        Suggestion suggest;
        suggest_init(&suggest, member);
        for (int i = 0; i < checker->program->functions.count; i++) {
            const char *fname = LIST_AT(checker->program->functions, Function, i)->name;
            if (strncmp(fname, prefix, prefix_len) == 0) {
                has_pkg = true;
                suggest_consider(&suggest, member, fname + prefix_len);
            }
        }
        if (has_pkg) {
            if (suggest.best != NULL) {
                compile_error(call->line, call->column, "package '%s' has no function '%s'; did you mean '%s.%s'?",
                              pkg, member, pkg, suggest.best);
            }
            compile_error(call->line, call->column, "package '%s' has no function '%s'", pkg, member);
        }
        return false;
    }
    if (strcmp(pkg, "flag") == 0 && strcmp(member, "Parse") == 0 &&
        find_function(checker->program, "flag__ParseRaw") != NULL &&
        find_global(checker->program, "__os_args_data") != NULL) {
        bool zero_args = call->call.arguments.count == 0;
        bool os_args = false;
        if (call->call.arguments.count == 1) {
            Expression *a0 = LIST_AT(call->call.arguments, Expression, 0);
            os_args = a0->kind == EXPRESSION_FIELD && a0->field.base != NULL &&
                      a0->field.base->kind == EXPRESSION_NAME &&
                      strcmp(a0->field.base->name.name, "os") == 0 &&
                      strcmp(a0->field.name, "Args") == 0;
        }
        if (zero_args || os_args) {
            checker->program->uses_os_args = true;
            call->call.callee = NULL;
            call->call.name = "flag__ParseRaw";
            call->call.arguments = (PointerList){0};
            Expression *data_arg = new_expression(EXPRESSION_NAME, call->line, call->column);
            data_arg->name.name = "__os_args_data";
            Expression *len_arg = new_expression(EXPRESSION_NAME, call->line, call->column);
            len_arg->name.name = "__os_args_len";
            arena_list_push(&call->call.arguments, data_arg);
            arena_list_push(&call->call.arguments, len_arg);
            return true;
        }
    }
    call->call.callee = NULL;
    call->call.name = mangled;
    return true;
}

bool rewrite_struct_method(Checker *checker, Expression *call) {
    Expression *callee = call->call.callee;
    if (callee == NULL || callee->kind != EXPRESSION_FIELD) {
        return false;
    }
    Expression *base = callee->field.base;
    ValueType base_type = check_expression(checker, base);
    const StructType *structure = NULL;
    if (base_type == TYPE_STRUCT && base->shape != NULL) {
        structure = base->shape->structure;
    } else if (base_type == TYPE_POINTER && base->shape != NULL && base->shape->element != NULL &&
               base->shape->element->kind == TYPE_STRUCT) {
        structure = base->shape->element->structure;
    }
    if (structure == NULL) {
        return false;
    }
    size_t size = strlen(structure->name) + strlen(callee->field.name) + 3;
    char *mangled = arena_alloc(size);
    snprintf(mangled, size, "%s__%s", structure->name, callee->field.name);
    Function *method = find_function(checker->program, mangled);
    if (method == NULL || method->parameters.count == 0) {
        return false;
    }
    const Parameter *receiver = LIST_AT(method->parameters, Parameter, 0);
    Expression *receiver_arg = base;
    if (receiver->type == TYPE_POINTER && base_type == TYPE_STRUCT) {
        Expression *address = new_expression(EXPRESSION_ADDRESS, base->line, base->column);
        address->unary.operand = base;
        receiver_arg = address;
    }
    PointerList arguments = {0};
    arena_list_push(&arguments, receiver_arg);
    for (int i = 0; i < call->call.arguments.count; i++) {
        arena_list_push(&arguments, call->call.arguments.items[i]);
    }
    call->call.callee = NULL;
    call->call.name = method->name;
    call->call.arguments = arguments;
    return true;
}

ValueType check_call(Checker *checker, Expression *call) {
    if (call->call.map_keys != NULL) {
        return call->call.map_membership ? TYPE_BOOL : TYPE_INT;
    }
    if (call->call.is_print_sequence) {
        return TYPE_VOID;
    }
    if (call->call.callee == NULL) {
        if (call->call.type_args.count == 1) {
            Symbol *maybe_arr = scopes_find(&checker->scopes, call->call.name);
            Shape *only_arg = LIST_AT(call->call.type_args, Shape, 0);
            if (maybe_arr != NULL && only_arg->kind == TYPE_STRUCT && only_arg->type_args.count == 0) {
                Expression *base = new_expression(EXPRESSION_NAME, call->line, call->column);
                base->name.name = call->call.name;
                Expression *idx = new_expression(EXPRESSION_NAME, only_arg->line, only_arg->column);
                idx->name.name = only_arg->struct_name;
                Expression *index_expr = new_expression(EXPRESSION_INDEX, call->line, call->column);
                index_expr->index.base = base;
                index_expr->index.index = idx;
                call->call.callee = index_expr;
                call->call.type_args = (PointerList){0};
            }
        }
        if (call->call.callee == NULL && rewrite_closure_call(checker, call)) {
        } else if (call->call.callee == NULL) {
            Symbol *variable = scopes_find(&checker->scopes, call->call.name);
            if (variable != NULL) {
                Expression *callee = new_expression(EXPRESSION_NAME, call->line, call->column);
                callee->name.name = call->call.name;
                call->call.callee = callee;
            }
        }
    } else if (call->call.callee->is_func_literal) {
        rewrite_closure_call(checker, call);
    }
    if (try_check_tagged_variant_call(checker, call)) {
        return TYPE_STRUCT;
    }
    if (call->call.callee != NULL && !rewrite_package_call(checker, call) &&
        !rewrite_array_method(checker, call) && !rewrite_struct_method(checker, call)) {
        if (call->call.callee->kind == EXPRESSION_FIELD &&
            call->call.callee->field.base->type == TYPE_STRING &&
            strcmp(call->call.callee->field.name, "Error") == 0 &&
            call->call.arguments.count == 0) {
            Expression base_copy = *call->call.callee->field.base;
            *call = base_copy;
            return TYPE_STRING;
        }
        return check_indirect_call(checker, call);
    }
    if (strcmp(call->call.name, "print") == 0) {
        checker->program->uses_stdio = true;
        return check_print(checker, call, true, false);
    }
    if (strcmp(call->call.name, "free") == 0) {
        return check_free(checker, call);
    }
    Function *function = find_function(checker->program, call->call.name);
    if (function == NULL) {
        if (strcmp(call->call.name, "range") == 0) {
            compile_error(call->line, call->column, "use range in a loop, as in for i in range(10) { ... }");
        }
        if (strcmp(call->call.name, "shrink_array") == 0) {
            return check_shrink_array(checker, call);
        }
        if (strcmp(call->call.name, "shrink_string") == 0) {
            return check_shrink_string(checker, call);
        }
        if (strcmp(call->call.name, "clone") == 0) {
            return check_clone(checker, call);
        }
        if (strcmp(call->call.name, "has_key") == 0) {
            return check_map_membership(checker, call);
        }
        if (strcmp(call->call.name, "slice") == 0) {
            return check_slice(checker, call);
        }
        if (strcmp(call->call.name, "append") == 0) {
            return check_append(checker, call);
        }
        if (strcmp(call->call.name, "printf") == 0) {
            checker->program->uses_stdio = true;
            return check_print(checker, call, false, false);
        }
        if (strcmp(call->call.name, "panic") == 0) {
            return check_panic(checker, call);
        }
        if (strcmp(call->call.name, "error") == 0 && call->call.arguments.count == 1) {
            Expression *operand = LIST_AT(call->call.arguments, Expression, 0);
            ValueType operand_type = check_expression(checker, operand);
            if (operand_type != TYPE_STRING &&
                !(operand_type == TYPE_POINTER && (operand->shape == NULL || operand->shape->element->kind == TYPE_CHAR))) {
                compile_error(operand->line, operand->column, "error() needs a string or nil, not %s", type_with_article(operand_type));
            }
            Expression copy = *operand;
            *call = copy;
            call->type = TYPE_STRING;
            call->shape = NULL;
            return TYPE_STRING;
        }
        if (strcmp(call->call.name, "len") == 0) {
            if (call->call.arguments.count != 1) {
                compile_error(call->line, call->column, "len takes exactly one argument, not %d", call->call.arguments.count);
            }
            Expression *base = LIST_AT(call->call.arguments, Expression, 0);
            call->kind = EXPRESSION_FIELD;
            call->field.base = base;
            call->field.name = "length";
            call->field.field = NULL;
            call->field.is_length = false;
            return check_field(checker, call);
        }
        if (call->call.arguments.count == 1 && find_enum(checker->program, call->call.name) != NULL) {
            Shape *enum_shape = new_shape(TYPE_STRUCT, call->line, call->column);
            enum_shape->struct_name = call->call.name;
            Expression *operand = LIST_AT(call->call.arguments, Expression, 0);
            call->kind = EXPRESSION_CAST;
            call->cast.shape = enum_shape;
            call->cast.target = TYPE_STRUCT;
            call->cast.operand = operand;
            return check_expression(checker, call);
        }
        Suggestion suggest;
        suggest_init(&suggest, call->call.name);
        static const char *const BUILTINS[] = {
            "print", "printf", "len", "panic", "clone", "slice", "append", "free", "error", "has_key",
        };
        for (size_t i = 0; i < sizeof BUILTINS / sizeof BUILTINS[0]; i++) {
            suggest_consider(&suggest, call->call.name, BUILTINS[i]);
        }
        for (int i = 0; i < checker->program->functions.count; i++) {
            suggest_consider(&suggest, call->call.name, LIST_AT(checker->program->functions, Function, i)->name);
        }
        if (suggest.best != NULL) {
            compile_error(call->line, call->column, "function '%s' is not declared; did you mean '%s'?",
                          call->call.name, suggest.best);
        }
        compile_error(call->line, call->column, "function '%s' is not declared", call->call.name);
    }
    if (function != NULL) {
        function->is_referenced = true;
    }
    if (function->is_generic) {
        function = specialize_generic_function(checker, function, call);
        call->call.name = function->name;
    } else if (call->call.type_args.count > 0) {
        compile_error(call->line, call->column, "'%s' is not generic and does not accept type arguments", function->name);
    }
    if (strcmp(function->name, "input") == 0 && function->is_library && call->call.arguments.count == 0 &&
        function->parameters.count == 1) {
        Expression *prompt = new_expression(EXPRESSION_STRING, call->line, call->column);
        prompt->string.bytes = "";
        arena_list_push(&call->call.arguments, prompt);
    }
    if (function->is_library && call->call.arguments.count == 1 && function->parameters.count == 0) {
        const char *prompted = strcmp(function->name, "read_int") == 0 ? "read_int_prompt" :
                               strcmp(function->name, "read_long") == 0 ? "read_long_prompt" :
                               strcmp(function->name, "read_float") == 0 || strcmp(function->name, "read_double") == 0 ? "read_double_prompt" : NULL;
        Function *replacement = prompted != NULL ? find_function(checker->program, prompted) : NULL;
        if (replacement != NULL) {
            function = replacement;
        }
    }
    bool needs_sret_hoist = function->sret_shape != NULL && call->call.arguments.count == function->parameters.count - 1;
    if (!needs_sret_hoist && call->call.arguments.count != function->parameters.count) {
        int visible = visible_parameter_count(function);
        if (function->extra_returns > 0 && call->call.arguments.count == visible) {
            compile_error(call->line, call->column,
                          "'%s' returns %d values; unpack them as 'a, b := ...' (use '_' to ignore)",
                          function->name, function->extra_returns + 1);
        }
        compile_error(call->line, call->column, "'%s' takes %d argument(s), not %d",
                      function->name, visible, call->call.arguments.count);
    }
    if (function->result == RESULT_PENDING || function->result == RESULT_INFERRED_BODY) {
        infer_function_result(checker->program, function, call->line, call->column);
    }
    for (int index = 0; index < call->call.arguments.count; index++) {
        Expression *argument = LIST_AT(call->call.arguments, Expression, index);
        Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        ValueType type = check_expression(checker, argument);
        if (index == 1 && strcmp(function->name, "Channel__Send") == 0 &&
            (type == TYPE_STRING || owned_string(argument->shape))) {
            Function *send_str = find_function(checker->program, "Channel__SendString");
            if (send_str != NULL) {
                function = send_str;
                call->call.name = send_str->name;
                send_str->is_referenced = true;
                parameter = LIST_AT(function->parameters, Parameter, 1);
            }
        }
        store_text_as_char(parameter->shape, argument);
        if (parameter->type == TYPE_STRING && owned_string(argument->shape)) {
            hoist_owned_temporary(checker, argument);
        } else if (managed_array(parameter->shape) && pointer_mode(parameter->shape) == POINTER_SHARED) {
            hoist_owned_temporary(checker, argument);
        }
        if (is_aggregate(parameter->type) && !managed_array(parameter->shape)) {
            if (try_box_interface(checker, parameter->shape, argument)) {
                continue;
            }
            if (managed_array(argument->shape)) {
                hoist_owned_temporary(checker, argument);
                if (parameter->shape->kind != TYPE_ARRAY || !same_shape(argument->shape->element, parameter->shape->element)) {
                    compile_error(argument->line, argument->column, "argument %d of '%s' must be %s, not %s", index + 1,
                                  function->name, describe_shape(parameter->shape), describe_shape(argument->shape));
                }
                if (checker->function != NULL) {
                    checker->function->has_managed_values = true;
                }
                continue;
            }
            reject_readonly_borrow(argument);
            check_aggregate_argument(argument, parameter, function, index);
            if (is_aggregate(type) && (function->body == NULL || function->extern_dll != NULL)) {
                expose_reference_place(argument);
            }
            continue;
        }
        if (!can_store_shape(parameter->shape, argument)) {
            if (pointer_mode(parameter->shape) != POINTER_RAW || pointer_mode(argument->shape) != POINTER_RAW) {
                compile_error(argument->line, argument->column, "argument %d of '%s' must be %s, but has type %s",
                              index + 1, function->name, describe_shape(parameter->shape),
                              argument->shape != NULL ? describe_shape(argument->shape) : type_name(type));
            }
            compile_error(argument->line, argument->column, "argument %d of '%s' must be %s, not %s; convert it with (%s)",
                          index + 1, function->name, type_with_article(parameter->type), type_with_article(type), type_name(parameter->type));
        }
        if (parameter->type == TYPE_POINTER && argument->type == TYPE_ARRAY) {
            reject_readonly_borrow(argument);
            expose_reference_place(argument);
        }
    }
    call->call.target = function;
    enqueue_library_check(checker->program, function);
    call->shape = function->return_shape;
    if ((checker->program->cpu == TARGET_CPU_ARM64 || checker->program->cpu == TARGET_CPU_RISCV64
#ifdef RAZUM_LINUX32_ENCODER
         || linux32_cpu(checker->program->cpu)
#endif
        ) && !checker->program->native_text) {
        checker->program->native_text = linux_text_replacement(function) != NULL && strcmp(function->name, "length") != 0;
    }
    if (function->is_library && function->return_type == TYPE_VOID && function->parameters.count == 1) {
        const char *path = function->source_path;
        ValueType parameter = LIST_AT(function->parameters, Parameter, 0)->type;
        if (is_floating(parameter)) {
            checker->program->native_stdio |= strcmp(path, "<rzc>/libraries/stdio/output/print_double.rz") == 0 ||
                                             strcmp(path, "<rzc>/libraries/stdio/output/print_float.rz") == 0 ||
                                             strcmp(path, "<rzc>/libraries/stdio/output/write_double.rz") == 0 ||
                                             strcmp(path, "<rzc>/libraries/stdio/output/write_float.rz") == 0;
        } else if (parameter == TYPE_STRING) {
            checker->program->native_stdio |= strcmp(path, "<rzc>/libraries/stdio/output/write_formatted_text.rz") == 0;
        }
    } else if (function->is_library && function->return_type == TYPE_DOUBLE &&
               (function->parameters.count == 0 || function->parameters.count == 1)) {
        checker->program->native_stdio |= strcmp(function->source_path, "<rzc>/libraries/stdio/input/read_double.rz") == 0 ||
                                         strcmp(function->source_path, "<rzc>/libraries/stdio/input/read_double_prompt.rz") == 0;
    }
    if (checker->function != NULL) {
        checker->function->has_managed_values |= function->managed_signature;
    }
    if (needs_sret_hoist) {
        hoist_sret_call(checker, call, function);
        return TYPE_STRUCT;
    }
    return function->return_type;
}
