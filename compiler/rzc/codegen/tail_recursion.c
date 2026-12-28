#include "codegen/codegen.h"

static bool is_wide_integer(ValueType type) {
    return type == TYPE_LONG || type == TYPE_ULONG;
}

static Expression *self_call(const Function *function, Expression *expression) {
    if (expression != NULL && expression->kind == EXPRESSION_CALL && expression->call.target == function) {
        return expression;
    }
    return NULL;
}

static Expression *tail_call(const Function *function, Expression *expression, Expression **prefix, bool allow_add) {
    if (allow_add && expression != NULL && expression->kind == EXPRESSION_BINARY && expression->binary.operator == OP_ADD &&
        is_wide_integer(expression->binary.operation)) {
        Expression *call = self_call(function, expression->binary.right);
        if (call != NULL) {
            *prefix = expression->binary.left;
            return call;
        }
    }
    return self_call(function, expression);
}

enum { TAIL_DIRECT = 1, TAIL_ADD = 2 };

static int tail_returns(const Function *function, const Statement *statement, bool allow_add) {
    if (statement == NULL) {
        return 0;
    }
    int found = 0;
    switch (statement->kind) {
        case STATEMENT_RETURN: {
            Expression *prefix = NULL;
            if (tail_call(function, statement->return_value, &prefix, allow_add) == NULL) {
                return 0;
            }
            return prefix == NULL ? TAIL_DIRECT : TAIL_ADD;
        }
        case STATEMENT_IF:
            return tail_returns(function, statement->if_statement.then_branch, allow_add) |
                   tail_returns(function, statement->if_statement.else_branch, allow_add);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return tail_returns(function, statement->while_statement.body, allow_add);
        case STATEMENT_FOR:
            return tail_returns(function, statement->for_statement.body, allow_add);
        case STATEMENT_BLOCK:
            for (int index = 0; index < statement->block.count; index++) {
                found |= tail_returns(function, LIST_AT(statement->block, Statement, index), allow_add);
            }
            return found;
        case STATEMENT_SWITCH:
            for (int index = 0; index < statement->switch_statement.cases.count; index++) {
                SwitchCase *branch = LIST_AT(statement->switch_statement.cases, SwitchCase, index);
                found |= tail_returns(function, branch->body, allow_add);
            }
            return found;
        default:
            return 0;
    }
}

void setup_tail_recursion(FunctionContext *context) {
    const Function *function = context->function;
    if (!context->program->optimize || function->has_managed_values ||
        function->parameters.count < 1 || function->parameters.count > 4 ||
        function->return_type == TYPE_VOID || is_aggregate(function->return_type) ||
        managed_array(function->return_shape)) {
        return;
    }
    for (int index = 0; index < function->parameters.count; index++) {
        const Symbol *param = LIST_AT(function->parameters, Parameter, index)->symbol;
        if (param == NULL || param->address_taken || param->is_reference || is_aggregate(param->type) ||
            managed_array(param->shape)) {
            return;
        }
    }
    for (int index = 0; index < function->locals.count; index++) {
        const Symbol *local = LIST_AT(function->locals, Symbol, index);
        if (local->address_taken || is_aggregate(local->type)) {
            return;
        }
    }
    const Symbol *p0 = LIST_AT(function->parameters, Parameter, 0)->symbol;
    bool allow_add = function->parameters.count == 1 && is_wide_integer(function->return_type) &&
                     is_wide_integer(p0->type) && p0->register_name != NULL;
    int mode = tail_returns(function, function->body, allow_add);
    if ((mode & TAIL_ADD) != 0) {
        static const char *const REGISTERS[] = {"rbx", "rsi", "rdi", "r12", "r13", "r14", "r15"};
        if (context->saved_count == (int)(sizeof REGISTERS / sizeof REGISTERS[0])) {
            return;
        }
        context->tail_sum = REGISTERS[context->saved_count];
        context->saved_registers[context->saved_count++] = context->tail_sum;
    }
    if (mode != 0) {
        context->tail_label = new_label(context, "recur");
    }
}

static bool same_param_arg(const Expression *arg, const Symbol *param) {
    return arg != NULL && arg->kind == EXPRESSION_NAME && arg->name.symbol == param;
}

bool emit_tail_return(FunctionContext *context, Expression *expression) {
    Expression *prefix = NULL;
    Expression *call = tail_call(context->function, expression, &prefix, context->tail_sum != NULL);
    if (call == NULL) {
        return false;
    }
    if (prefix != NULL) {
        emit_int(context, prefix);
        emit(context, "add %s, rax", context->tail_sum);
    }
    int count = context->function->parameters.count;
    if (count == 1) {
        const Symbol *param = LIST_AT(context->function->parameters, Parameter, 0)->symbol;
        Expression *argument = LIST_AT(call->call.arguments, Expression, 0);
        if (!same_param_arg(argument, param)) {
            if (is_floating(param->type)) {
                emit_value(context, argument, param->type);
                emit_store_floating(context, param);
            } else if (param->register_name != NULL && is_wide_integer(param->type) &&
                       emit_wide_offset(context, argument, param->register_name)) {
            } else {
                emit_value(context, argument, param->type);
                emit(context, "mov %s, rax", memory_operand(param).text);
            }
        }
        emit(context, "jmp %s", context->tail_label);
        return true;
    }
    Operand temps[4];
    bool changed[4] = {false, false, false, false};
    int temp_used = 0;
    for (int i = 0; i < count; i++) {
        const Symbol *param = LIST_AT(context->function->parameters, Parameter, i)->symbol;
        Expression *argument = LIST_AT(call->call.arguments, Expression, i);
        if (same_param_arg(argument, param)) {
            continue;
        }
        changed[i] = true;
        emit_value(context, argument, param->type);
        temps[i] = acquire_temp(context);
        temp_used++;
        if (is_floating(param->type)) {
            emit(context, "movsd %s, xmm0", temps[i].text);
        } else {
            emit(context, "mov %s, rax", temps[i].text);
        }
    }
    for (int i = 0; i < count; i++) {
        if (!changed[i]) {
            continue;
        }
        const Symbol *param = LIST_AT(context->function->parameters, Parameter, i)->symbol;
        if (is_floating(param->type)) {
            emit(context, "movsd xmm0, %s", temps[i].text);
            emit_store_floating(context, param);
        } else {
            emit(context, "mov rax, %s", temps[i].text);
            emit(context, "mov %s, rax", memory_operand(param).text);
        }
    }
    for (int i = 0; i < temp_used; i++) {
        release_temp(context);
    }
    emit(context, "jmp %s", context->tail_label);
    return true;
}
