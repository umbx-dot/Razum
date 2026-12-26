#include "checking/infer_ownership_internal.h"

static bool promote_struct_string_fields_in_stmt(const Program *program, const Statement *stmt) {
    if (stmt == NULL) {
        return false;
    }
    bool promoted = false;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                promoted |= promote_struct_string_fields_in_stmt(program, LIST_AT(stmt->block, Statement, i));
            }
            return promoted;
        case STATEMENT_DECLARATION:
            if (stmt->declaration.shape != NULL && stmt->declaration.shape->kind == TYPE_STRUCT &&
                stmt->declaration.initial != NULL && stmt->declaration.initial->kind == EXPRESSION_LIST &&
                !stmt->declaration.initial->is_format && stmt->declaration.initial->literal_keys == NULL) {
                StructType *structure = find_struct(program, stmt->declaration.shape->struct_name);
                if (structure != NULL) {
                    int n = stmt->declaration.initial->list.count < structure->fields.count
                        ? stmt->declaration.initial->list.count : structure->fields.count;
                    for (int i = 0; i < n; i++) {
                        Field *field = LIST_AT(structure->fields, Field, i);
                        const Expression *val = LIST_AT(stmt->declaration.initial->list, Expression, i);
                        if (field->shape->kind == TYPE_STRING && !owned_string(field->shape) &&
                            infer_ownership_expr_produces_owned_string(program, val)) {
                            Shape *owned = new_shape(TYPE_ARRAY, field->shape->line, field->shape->column);
                            owned->element = new_shape(TYPE_CHAR, field->shape->line, field->shape->column);
                            owned->count = OWNED_STRING_COUNT;
                            owned->pointer_mode = POINTER_OWNED;
                            field->shape = owned;
                            structure->layout = LAYOUT_PENDING;
                            structure->has_owned_fields = true;
                            layout_struct(program, structure);
                            promoted = true;
                        }
                    }
                }
            }
            return promoted;
        case STATEMENT_IF:
            return promote_struct_string_fields_in_stmt(program, stmt->if_statement.then_branch) ||
                   promote_struct_string_fields_in_stmt(program, stmt->if_statement.else_branch);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return promote_struct_string_fields_in_stmt(program, stmt->while_statement.body);
        case STATEMENT_FOR:
            return promote_struct_string_fields_in_stmt(program, stmt->for_statement.body);
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                promoted |= promote_struct_string_fields_in_stmt(program, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body);
            }
            return promoted;
        default:
            return false;
    }
}

void infer_ownership(Program *program) {
    for (int i = 0; i < program->functions.count; i++) {
        Function *function = LIST_AT(program->functions, Function, i);
        if (function->is_generic) {
            continue;
        }
        if (function->body != NULL && function->extern_dll == NULL) {
            promote_struct_string_fields_in_stmt(program, function->body);
        }
    }
    for (int i = 0; i < program->functions.count; i++) {
        Function *function = LIST_AT(program->functions, Function, i);
        if (function->is_generic || function->body == NULL || function->extern_dll != NULL || function->is_exported) {
            continue;
        }
        for (int p = 0; p < function->parameters.count; p++) {
            Parameter *parameter = LIST_AT(function->parameters, Parameter, p);
            if (parameter->shape->kind == TYPE_POINTER && parameter->shape->pointer_mode == POINTER_RAW &&
                infer_ownership_is_owned_struct_shape(program, parameter->shape->element)) {
                parameter->shape->pointer_mode = infer_ownership_statement_mutates_param(program, function->body, parameter->name)
                    ? POINTER_EXCLUSIVE : POINTER_SHARED;
            }
        }
    }
    bool changed = true;
    for (int pass = 0; changed && pass < 16; pass++) {
        changed = false;
        for (int i = 0; i < program->functions.count; i++) {
            Function *function = LIST_AT(program->functions, Function, i);
            if (function->is_generic || function->body == NULL || function->extern_dll != NULL || function->is_exported) {
                continue;
            }
            for (int p = 0; p < function->parameters.count; p++) {
                Parameter *parameter = LIST_AT(function->parameters, Parameter, p);
                if (parameter->shape->kind == TYPE_POINTER && parameter->shape->pointer_mode == POINTER_SHARED &&
                    infer_ownership_is_owned_struct_shape(program, parameter->shape->element) &&
                    infer_ownership_statement_mutates_param(program, function->body, parameter->name)) {
                    parameter->shape->pointer_mode = POINTER_EXCLUSIVE;
                    changed = true;
                }
                if (infer_ownership_is_unsized_slice(parameter->shape) && parameter->shape->pointer_mode == POINTER_RAW &&
                    infer_ownership_statement_consumes_slice(program, function->body, parameter->name)) {
                    parameter->shape->pointer_mode = POINTER_OWNED;
                    changed = true;
                }
            }
            bool needs_return_scan =
                (function->return_shape->kind == TYPE_STRING && !owned_string(function->return_shape)) ||
                infer_ownership_is_unsized_slice(function->return_shape);
            if (!needs_return_scan) {
                continue;
            }
            ReturnScan scan = {.program = program, .function = function};
            infer_ownership_scan_returns(&scan, function->body);
            if (function->return_shape->kind == TYPE_STRING && !owned_string(function->return_shape) &&
                scan.returns_owned_string) {
                Shape *owned = new_shape(TYPE_ARRAY, function->return_shape->line, function->return_shape->column);
                owned->element = new_shape(TYPE_CHAR, function->return_shape->line, function->return_shape->column);
                owned->count = OWNED_STRING_COUNT;
                owned->pointer_mode = POINTER_OWNED;
                function->return_shape = owned;
                function->return_type = TYPE_ARRAY;
                changed = true;
            } else if (infer_ownership_is_unsized_slice(function->return_shape) && function->return_shape->pointer_mode == POINTER_RAW) {
                if (scan.borrow_source > 0) {
                    function->return_shape->pointer_mode = POINTER_SHARED;
                    function->borrow_source = scan.borrow_source;
                    Parameter *source = LIST_AT(function->parameters, Parameter, scan.borrow_source - 1);
                    if (infer_ownership_is_unsized_slice(source->shape) && source->shape->pointer_mode == POINTER_RAW) {
                        source->shape->pointer_mode = POINTER_SHARED;
                    }
                    changed = true;
                } else if (scan.returns_owned_slice) {
                    function->return_shape->pointer_mode = POINTER_OWNED;
                    changed = true;
                } else if (scan.returned_param > 0) {
                    Parameter *source = LIST_AT(function->parameters, Parameter, scan.returned_param - 1);
                    if (infer_ownership_is_unsized_slice(source->shape)) {
                        function->return_shape->pointer_mode = POINTER_OWNED;
                        source->shape->pointer_mode = POINTER_OWNED;
                        changed = true;
                    }
                }
            }
            if (infer_ownership_is_unsized_slice(function->return_shape) && function->return_shape->pointer_mode == POINTER_OWNED &&
                scan.returned_param > 0) {
                Parameter *source = LIST_AT(function->parameters, Parameter, scan.returned_param - 1);
                if (infer_ownership_is_unsized_slice(source->shape) && source->shape->pointer_mode == POINTER_RAW) {
                    source->shape->pointer_mode = POINTER_OWNED;
                    changed = true;
                }
            }
        }
    }
}
