#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static StructType *resolve_assert_struct(Program *program, Shape *target, bool *is_ptr, int line, int col) {
    resolve_shape(program, target);
    *is_ptr = false;
    if (target->kind == TYPE_POINTER && target->element != NULL &&
        target->element->kind == TYPE_STRUCT && target->element->structure != NULL &&
        target->element->structure->interface_type == NULL) {
        *is_ptr = true;
        StructType *st = target->element->structure;
        if (st->type_id == 0) {
            st->type_id = ++program->next_type_id;
        }
        return st;
    }
    if (target->kind == TYPE_STRUCT && target->structure != NULL && target->structure->interface_type == NULL) {
        StructType *st = target->structure;
        if (st->type_id == 0) {
            st->type_id = ++program->next_type_id;
        }
        return st;
    }
    compile_error(line, col, "type assertion target must be a concrete struct or pointer to struct, not %s",
                  describe_shape(target));
}

static Expression *make_tid_cmp(Expression *operand, int64_t type_id, Operator op, int line, int col) {
    Expression *tid = new_expression(EXPRESSION_FIELD, line, col);
    tid->field.base = operand;
    tid->field.name = "type_id";
    Expression *expected = new_expression(EXPRESSION_INT, line, col);
    expected->int_literal.value = type_id;
    expected->int_literal.literal_type = TYPE_LONG;
    Expression *cmp = new_expression(EXPRESSION_BINARY, line, col);
    cmp->binary.operator = op;
    cmp->binary.left = tid;
    cmp->binary.right = expected;
    return cmp;
}

static Expression *make_data_extract(Expression *op_copy, Shape *target, bool is_ptr, int line, int col) {
    Expression *data = new_expression(EXPRESSION_FIELD, line, col);
    data->field.base = op_copy;
    data->field.name = "data";
    Shape *ptr_shape = is_ptr ? clone_shape(target) : new_shape(TYPE_POINTER, line, col);
    if (!is_ptr) {
        ptr_shape->element = clone_shape(target);
    }
    Expression *cast = new_expression(EXPRESSION_CAST, line, col);
    cast->cast.target = TYPE_POINTER;
    cast->cast.shape = ptr_shape;
    cast->cast.operand = data;
    if (is_ptr) {
        return cast;
    }
    Expression *deref = new_expression(EXPRESSION_DEREF, line, col);
    deref->unary.operand = cast;
    return deref;
}

ValueType check_type_assert(Checker *checker, Expression *expression) {
    int line = expression->line;
    int col = expression->column;
    Expression *operand = expression->type_assert.operand;
    Shape *target = expression->type_assert.target;
    check_expression(checker, operand);
    if (!is_interface_shape(operand->shape)) {
        compile_error(line, col, "type assertion requires an interface value, not %s",
                      operand->shape != NULL ? describe_shape(operand->shape) : type_with_article(operand->type));
    }
    bool is_ptr = false;
    StructType *st = resolve_assert_struct(checker->program, target, &is_ptr, line, col);
    if (checker->hoist_target == NULL) {
        compile_error(line, col, "type assertion cannot be used in this context");
    }
    Expression *op_copy = new_expression(operand->kind, line, col);
    *op_copy = *operand;
    Expression *pcall = new_expression(EXPRESSION_CALL, line, col);
    pcall->call.name = "panic";
    Expression *pmsg = new_expression(EXPRESSION_STRING, line, col);
    pmsg->string.bytes = "interface type assertion failed";
    pmsg->string.length = 31;
    arena_list_push(&pcall->call.arguments, pmsg);
    Statement *pstmt = new_statement(STATEMENT_CALL, line, col);
    pstmt->call = pcall;
    Statement *guard = new_statement(STATEMENT_IF, line, col);
    guard->if_statement.condition = make_tid_cmp(operand, st->type_id, OP_NOT_EQUAL, line, col);
    guard->if_statement.then_branch = pstmt;
    check_statement(checker, guard);
    arena_list_push(checker->hoist_target, guard);

    Expression *extracted = make_data_extract(op_copy, target, is_ptr, line, col);
    *expression = *extracted;
    return check_expression(checker, expression);
}

void check_type_assert_bind(Checker *checker, Statement *statement) {
    int line = statement->line;
    int col = statement->column;
    PointerList targets = statement->multi_bind.targets;
    bool is_declare = statement->multi_bind.is_declare;
    Expression *expr = statement->multi_bind.call;
    if (targets.count != 2) {
        compile_error(line, col, "type assertion returns 2 values (value, ok), not %d", targets.count);
    }
    Expression *operand = expr->type_assert.operand;
    Shape *target = expr->type_assert.target;
    check_expression(checker, operand);
    if (!is_interface_shape(operand->shape)) {
        compile_error(line, col, "type assertion requires an interface value");
    }
    bool is_ptr = false;
    StructType *st = resolve_assert_struct(checker->program, target, &is_ptr, line, col);
    const char *val_name = LIST_AT(targets, char, 0);
    const char *ok_name = LIST_AT(targets, char, 1);

    Expression *op_copy = new_expression(operand->kind, line, col);
    *op_copy = *operand;
    const char *ok_slot = ok_name;
    if (!is_declare || strcmp(ok_name, "_") == 0) {
        char buf[32];
        snprintf(buf, sizeof buf, "@ta_ok_%d", checker->temp_counter++);
        ok_slot = arena_copy_text(buf, strlen(buf));
    }
    Statement *ok_decl = new_statement(STATEMENT_DECLARATION, line, col);
    ok_decl->declaration.name = ok_slot;
    ok_decl->declaration.shape = new_shape(TYPE_BOOL, line, col);
    ok_decl->declaration.type = TYPE_BOOL;
    ok_decl->declaration.initial = make_tid_cmp(operand, st->type_id, OP_EQUAL, line, col);
    check_statement(checker, ok_decl);
    if (ok_decl->declaration.symbol != NULL) {
        ok_decl->declaration.symbol->is_multi_return = true;
    }
    arena_list_push(checker->hoist_target, ok_decl);
    if (!is_declare && strcmp(ok_name, "_") != 0) {
        Expression *lhs = new_expression(EXPRESSION_NAME, line, col);
        lhs->name.name = ok_name;
        Expression *rhs = new_expression(EXPRESSION_NAME, line, col);
        rhs->name.name = ok_slot;
        Statement *ok_asgn = new_statement(STATEMENT_ASSIGNMENT, line, col);
        ok_asgn->assignment.target = lhs;
        ok_asgn->assignment.operator = OP_ASSIGN;
        ok_asgn->assignment.value = rhs;
        check_statement(checker, ok_asgn);
        arena_list_push(checker->hoist_target, ok_asgn);
    }
    if (strcmp(val_name, "_") == 0) {
        statement->kind = STATEMENT_BLOCK;
        statement->block = (PointerList){0};
        return;
    }
    if (is_declare) {
        Statement *vdecl = new_statement(STATEMENT_DECLARATION, line, col);
        vdecl->declaration.name = val_name;
        vdecl->declaration.shape = clone_shape(target);
        vdecl->declaration.type = target->kind;
        check_statement(checker, vdecl);
        if (vdecl->declaration.symbol != NULL) {
            vdecl->declaration.symbol->is_multi_return = true;
        }
        arena_list_push(checker->hoist_target, vdecl);
    }
    Expression *vlhs = new_expression(EXPRESSION_NAME, line, col);
    vlhs->name.name = val_name;
    Statement *assign = new_statement(STATEMENT_ASSIGNMENT, line, col);
    assign->assignment.target = vlhs;
    assign->assignment.operator = OP_ASSIGN;
    assign->assignment.value = make_data_extract(op_copy, target, is_ptr, line, col);
    Statement *cond_ok = new_statement(STATEMENT_IF, line, col);
    Expression *ok_ref = new_expression(EXPRESSION_NAME, line, col);
    ok_ref->name.name = ok_slot;
    cond_ok->if_statement.condition = ok_ref;
    cond_ok->if_statement.then_branch = assign;
    check_statement(checker, cond_ok);
    *statement = *cond_ok;
}
