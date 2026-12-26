#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static Function *ensure_slice_clone_helper(Program *program, const Shape *element, const char *source_text) {
    int line = 0;
    int column = 1;
    const char *elem_desc = describe_shape(element);
    size_t name_size = strlen(elem_desc) + 24;
    char *helper_name = arena_alloc(name_size);
    snprintf(helper_name, name_size, "__rz_clone_slice_%s", elem_desc);
    for (char *p = helper_name; *p != '\0'; p++) {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_')) {
            *p = '_';
        }
    }
    Function *existing = find_function(program, helper_name);
    if (existing != NULL) {
        return existing;
    }
    Shape *src_shape = new_shape(TYPE_ARRAY, line, column);
    src_shape->element = element;
    src_shape->count = -1;
    src_shape->pointer_mode = POINTER_SHARED;
    Shape *ret_shape = new_shape(TYPE_ARRAY, line, column);
    ret_shape->element = element;
    ret_shape->count = -1;
    ret_shape->pointer_mode = POINTER_OWNED;
    Function *helper = arena_alloc(sizeof *helper);
    helper->name = helper_name;
    helper->return_shape = ret_shape;
    helper->return_type = TYPE_ARRAY;
    helper->result = RESULT_EXPLICIT;
    helper->line = line;
    helper->column = column;
    helper->source_path = "<rzc>/clone";
    helper->source_text = source_text != NULL ? source_text : "";
    helper->is_library = true;
    helper->has_managed_values = true;
    helper->managed_signature = true;
    helper->uses_new = true;
    Parameter *param = arena_alloc(sizeof *param);
    param->name = "src";
    param->shape = src_shape;
    param->type = TYPE_ARRAY;
    param->line = line;
    param->column = column;
    arena_list_push(&helper->parameters, param);
    Statement *body = new_statement(STATEMENT_BLOCK, line, column);
    Expression *src_ref0 = new_expression(EXPRESSION_NAME, line, column);
    src_ref0->name.name = "src";
    Expression *src_len = new_expression(EXPRESSION_FIELD, line, column);
    src_len->field.base = src_ref0;
    src_len->field.name = "length";
    Expression *alloc = new_expression(EXPRESSION_NEW, line, column);
    Shape *elem_copy = arena_alloc(sizeof *elem_copy);
    *elem_copy = *element;
    alloc->allocation.element = elem_copy;
    alloc->allocation.count = src_len;
    alloc->allocation.checked = true;
    Statement *dst_decl = new_statement(STATEMENT_DECLARATION, line, column);
    dst_decl->declaration.name = "dst";
    Shape *dst_shape = arena_alloc(sizeof *dst_shape);
    *dst_shape = *ret_shape;
    dst_decl->declaration.shape = dst_shape;
    dst_decl->declaration.type = TYPE_ARRAY;
    dst_decl->declaration.initial = alloc;
    arena_list_push(&body->block, dst_decl);
    Statement *i_decl = new_statement(STATEMENT_DECLARATION, line, column);
    i_decl->declaration.name = "i";
    i_decl->declaration.shape = new_shape(TYPE_LONG, line, column);
    i_decl->declaration.type = TYPE_LONG;
    i_decl->declaration.initial = new_expression(EXPRESSION_INT, line, column);
    Expression *i_cond_l = new_expression(EXPRESSION_NAME, line, column);
    i_cond_l->name.name = "i";
    Expression *src_ref1 = new_expression(EXPRESSION_NAME, line, column);
    src_ref1->name.name = "src";
    Expression *i_cond_r = new_expression(EXPRESSION_FIELD, line, column);
    i_cond_r->field.base = src_ref1;
    i_cond_r->field.name = "length";
    Expression *cond = new_expression(EXPRESSION_BINARY, line, column);
    cond->binary.operator = OP_LESS;
    cond->binary.left = i_cond_l;
    cond->binary.right = i_cond_r;
    Expression *i_inc_ref = new_expression(EXPRESSION_NAME, line, column);
    i_inc_ref->name.name = "i";
    Statement *step = new_statement(STATEMENT_INCREMENT, line, column);
    step->increment.target = i_inc_ref;
    step->increment.is_increment = true;
    Expression *dst_ref = new_expression(EXPRESSION_NAME, line, column);
    dst_ref->name.name = "dst";
    Expression *i_idx_l = new_expression(EXPRESSION_NAME, line, column);
    i_idx_l->name.name = "i";
    Expression *dst_elem = new_expression(EXPRESSION_INDEX, line, column);
    dst_elem->index.base = dst_ref;
    dst_elem->index.index = i_idx_l;
    Expression *src_ref2 = new_expression(EXPRESSION_NAME, line, column);
    src_ref2->name.name = "src";
    Expression *i_idx_r = new_expression(EXPRESSION_NAME, line, column);
    i_idx_r->name.name = "i";
    Expression *src_elem = new_expression(EXPRESSION_INDEX, line, column);
    src_elem->index.base = src_ref2;
    src_elem->index.index = i_idx_r;
    Statement *assign = new_statement(STATEMENT_ASSIGNMENT, line, column);
    assign->assignment.target = dst_elem;
    assign->assignment.operator = OP_ASSIGN;
    assign->assignment.value = src_elem;
    Statement *loop_body = new_statement(STATEMENT_BLOCK, line, column);
    arena_list_push(&loop_body->block, assign);
    Statement *loop = new_statement(STATEMENT_FOR, line, column);
    loop->for_statement.initial = i_decl;
    loop->for_statement.condition = cond;
    loop->for_statement.step = step;
    loop->for_statement.body = loop_body;
    arena_list_push(&body->block, loop);
    Expression *ret_ref = new_expression(EXPRESSION_NAME, line, column);
    ret_ref->name.name = "dst";
    Statement *ret = new_statement(STATEMENT_RETURN, line, column);
    ret->return_value = ret_ref;
    arena_list_push(&body->block, ret);
    helper->body = body;
    helper->result = RESULT_RESOLVED;
    arena_list_push(&program->functions, helper);
    Checker sub = {.program = program};
    check_function(&sub, helper);
    return helper;
}

ValueType check_clone(Checker *checker, Expression *call) {
    if (call->call.arguments.count != 1) {
        compile_error(call->line, call->column, "clone takes exactly one string or slice argument");
    }
    Expression *argument = LIST_AT(call->call.arguments, Expression, 0);
    ValueType type = check_expression(checker, argument);
    if (type == TYPE_STRING || owned_string(argument->shape)) {
        if (owned_string(argument->shape)) {
            hoist_owned_temporary(checker, argument);
        }
        Function *helper = text_helper_function(checker->program, "__rz_clone_string");
        call->call.name = helper->name;
        call->call.target = helper;
        call->shape = helper->return_shape;
        if (checker->function != NULL) {
            checker->function->has_managed_values = true;
        }
        return helper->return_type;
    }
    if (type == TYPE_ARRAY && argument->shape != NULL && argument->shape->element != NULL &&
        !owned_record(argument->shape->element)) {
        if (managed_array(argument->shape)) {
            hoist_owned_temporary(checker, argument);
        }
        Function *helper = ensure_slice_clone_helper(checker->program, argument->shape->element,
                                                     checker->function != NULL ? checker->function->source_text : "");
        call->call.name = helper->name;
        call->call.target = helper;
        call->shape = helper->return_shape;
        if (checker->function != NULL) {
            checker->function->has_managed_values = true;
        }
        return helper->return_type;
    }
    compile_error(argument->line, argument->column, "clone needs a string or slice, not %s",
                  argument->shape != NULL ? describe_shape(argument->shape) : type_with_article(type));
}
