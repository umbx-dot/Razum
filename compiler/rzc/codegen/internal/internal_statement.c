#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
InternalFlow internal_statement(InternalProgram *program, const Statement *statement) {
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            for (int index = 0; index < statement->block.count; index++) {
                InternalFlow result = internal_statement(program, LIST_AT(statement->block, Statement, index));
                if (result != INTERNAL_CONTINUES) {
                    return result;
                }
            }
            return internal_finish_statement(program, statement, INTERNAL_CONTINUES);
        case STATEMENT_DECLARATION: {
            const Symbol *symbol = statement->declaration.symbol;
            const Expression *value = statement->declaration.initial;
            bool stored;
#ifdef RAZUM_LINUX32_ENCODER
            if (linux32_cpu(program->cpu) && symbol != NULL &&
                (statement->declaration.array_view || managed_array(symbol->shape))) {
                stored = internal_linux32_bind(program, symbol, value, false);
                return internal_finish_statement(program, statement, stored ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED);
            }
            if (linux32_cpu(program->cpu) && symbol != NULL && is_aggregate(symbol->type)) {
                stored = internal_linux32_initialize(program, symbol->shape, internal_local(program, symbol), value);
                return internal_finish_statement(program, statement, stored ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED);
            }
#endif
#ifdef RAZUM_ARM64_ENCODER
            if (program->cpu == TARGET_CPU_ARM64 && symbol != NULL &&
                (statement->declaration.array_view || managed_array(symbol->shape))) {
                stored = internal_arm64_bind_array(program, symbol, value, false);
            } else
#endif
#ifdef RAZUM_RISCV64_ENCODER
            if (program->cpu == TARGET_CPU_RISCV64 && symbol != NULL &&
                (statement->declaration.array_view || managed_array(symbol->shape))) {
                stored = internal_riscv64_bind_array(program, symbol, value, false);
            } else if (program->cpu == TARGET_CPU_RISCV64 && symbol != NULL && is_aggregate(symbol->type)) {
                stored = internal_riscv64_initialize_stack(program, symbol->shape, internal_local(program, symbol), value);
            } else
#endif
            stored = internal_store(program, symbol, value, OP_ASSIGN);
            return internal_finish_statement(program, statement, stored ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED);
        }
        case STATEMENT_ASSIGNMENT: {
            const Expression *target = statement->assignment.target;
#ifdef RAZUM_LINUX32_ENCODER
            if (linux32_cpu(program->cpu) && target->kind == EXPRESSION_NAME &&
                (managed_array(target->shape) || (statement->replaces_owner && !owned_record(target->shape)))) {
                return internal_linux32_bind(program, target->name.symbol, statement->assignment.value, statement->replaces_owner)
                    ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
            }
            if (linux32_cpu(program->cpu) &&
                (is_aggregate(target->type) || target->kind == EXPRESSION_INDEX ||
                 target->kind == EXPRESSION_DEREF || target->kind == EXPRESSION_FIELD)) {
                return internal_linux32_assign(program, target, statement->assignment.value, statement->assignment.operator,
                                               statement->replaces_owner)
                    ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
            }
#endif
#ifdef RAZUM_ARM64_ENCODER
            if (program->cpu == TARGET_CPU_ARM64) {
                if (target->kind == EXPRESSION_NAME && managed_array(target->shape)) {
                    return internal_arm64_bind_array(program, target->name.symbol, statement->assignment.value,
                                                     statement->replaces_owner) ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
                }
                return internal_arm64_assign(program, target, statement->assignment.value, statement->assignment.operator,
                                             statement->replaces_owner) ?
                       INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
            }
#endif
#ifdef RAZUM_RISCV64_ENCODER
            if (program->cpu == TARGET_CPU_RISCV64 && target->kind == EXPRESSION_NAME && managed_array(target->shape)) {
                return internal_riscv64_bind_array(program, target->name.symbol, statement->assignment.value, statement->replaces_owner) ?
                       INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
            }
            if (program->cpu == TARGET_CPU_RISCV64 && statement->replaces_owner) {
                if (target->kind == EXPRESSION_NAME && owned_record(target->shape)) {
                    return internal_riscv64_assign_place(program, target, statement->assignment.value,
                                                         statement->assignment.operator, true) ?
                           INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
                }
                return target->kind == EXPRESSION_NAME && target->type == TYPE_POINTER &&
                       internal_riscv64_replace_pointer(program, target->name.symbol, statement->assignment.value) ?
                       INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
            }
            if (program->cpu == TARGET_CPU_RISCV64 &&
                (is_aggregate(target->type) || target->kind == EXPRESSION_INDEX ||
                 target->kind == EXPRESSION_DEREF || target->kind == EXPRESSION_FIELD ||
                 (target->kind == EXPRESSION_NAME && target->name.symbol->kind == SYMBOL_GLOBAL))) {
                return internal_riscv64_assign_place(program, target, statement->assignment.value,
                                                     statement->assignment.operator, false) ?
                       INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
            }
#endif
            return target->kind == EXPRESSION_NAME &&
                   internal_store(program, target->name.symbol, statement->assignment.value, statement->assignment.operator)
                ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
        }
        case STATEMENT_INCREMENT: {
            const Expression *target = statement->increment.target;
            Expression one = {.kind = EXPRESSION_INT, .type = TYPE_INT, .int_literal = {.value = 1, .literal_type = TYPE_INT}};
            Operator op = statement->increment.is_increment ? OP_ADD : OP_SUBTRACT;
#ifdef RAZUM_LINUX32_ENCODER
            if (linux32_cpu(program->cpu) &&
                (target->kind == EXPRESSION_INDEX || target->kind == EXPRESSION_DEREF || target->kind == EXPRESSION_FIELD)) {
                return internal_linux32_assign(program, target, &one, op, false) ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
            }
#endif
#ifdef RAZUM_ARM64_ENCODER
            if (program->cpu == TARGET_CPU_ARM64) {
                return internal_arm64_assign(program, target, &one, op, false) ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
            }
#endif
#ifdef RAZUM_RISCV64_ENCODER
            if (program->cpu == TARGET_CPU_RISCV64 &&
                (target->kind == EXPRESSION_INDEX || target->kind == EXPRESSION_DEREF || target->kind == EXPRESSION_FIELD ||
                 (target->kind == EXPRESSION_NAME && target->name.symbol->kind == SYMBOL_GLOBAL))) {
                return internal_riscv64_assign_place(program, target, &one, op, false) ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
            }
#endif
            return target->kind == EXPRESSION_NAME && internal_store(program, target->name.symbol, &one, op)
                ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
        }
        case STATEMENT_IF:
            return internal_finish_statement(program, statement, internal_if(program, statement));
        case STATEMENT_WHILE:
        case STATEMENT_FOR:
            return internal_finish_statement(program, statement, internal_loop(program, statement));
        case STATEMENT_DO:
            return program->cpu != TARGET_CPU_X64 ? internal_finish_statement(program, statement, internal_loop(program, statement)) :
                   INTERNAL_UNSUPPORTED;
        case STATEMENT_SWITCH:
#ifdef RAZUM_ARM64_ENCODER
            if (program->cpu == TARGET_CPU_ARM64) {
                return internal_finish_statement(program, statement, internal_arm64_switch(program, statement));
            }
#endif
#ifdef RAZUM_RISCV64_ENCODER
            if (program->cpu == TARGET_CPU_RISCV64) {
                return internal_finish_statement(program, statement, internal_riscv64_switch(program, statement));
            }
#endif
#ifdef RAZUM_LINUX32_ENCODER
            if (linux32_cpu(program->cpu)) {
                return internal_finish_statement(program, statement, internal_linux32_switch(program, statement));
            }
#endif
            return INTERNAL_UNSUPPORTED;
#if defined(RAZUM_ARM64_ENCODER) || defined(RAZUM_RISCV64_ENCODER)
        case STATEMENT_ASM:
#ifdef RAZUM_ARM64_ENCODER
            if (program->cpu == TARGET_CPU_ARM64) {
                return internal_arm64_asm(program, statement->asm_text, program->function->source_path, statement->line);
            }
#endif
#ifdef RAZUM_RISCV64_ENCODER
            if (program->cpu == TARGET_CPU_RISCV64) {
                return internal_riscv64_asm(program, statement->asm_text, program->function->source_path, statement->line);
            }
#endif
#ifdef RAZUM_LINUX32_ENCODER
            if (linux32_cpu(program->cpu) && statement->asm_text != NULL) {
                const char *text = statement->asm_text;
                while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') {
                    text++;
                }
                if (text[0] == 'u' && text[1] == 'd' && text[2] == '2') {
                    text += 3;
                    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') {
                        text++;
                    }
                    if (*text == '\0') {
                        if (!program->bounds_fault_label) {
                            program->bounds_fault_label = internal_label(program);
                        }
                        internal_instruction(program, ENCODER_JUMP, program->bounds_fault_label, 0);
                        return INTERNAL_RETURNS;
                    }
                }
            }
#endif
            return INTERNAL_UNSUPPORTED;
#endif
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE: {
            int target = statement->kind == STATEMENT_BREAK ? program->loop_end : program->loop_continue;
            if (target == 0) {
                return INTERNAL_UNSUPPORTED;
            }
#ifdef RAZUM_ARM64_ENCODER
            if (program->cpu == TARGET_CPU_ARM64 && !internal_arm64_drops(program, statement->owner_drops)) {
                return INTERNAL_UNSUPPORTED;
            }
#endif
#ifdef RAZUM_RISCV64_ENCODER
            if (program->cpu == TARGET_CPU_RISCV64 && !internal_riscv64_drops(program, statement->owner_drops)) {
                return INTERNAL_UNSUPPORTED;
            }
#endif
#ifdef RAZUM_LINUX32_ENCODER
            if (linux32_cpu(program->cpu) && !internal_linux32_drops(program, statement->owner_drops)) {
                return INTERNAL_UNSUPPORTED;
            }
#endif
            internal_instruction(program, ENCODER_JUMP, target, 0);
            return INTERNAL_RETURNS;
        }
        case STATEMENT_RETURN: {
            const Expression *value = statement->return_value;
            int tail_label = -1;
#ifdef RAZUM_LINUX32_ENCODER
            if (linux32_cpu(program->cpu) &&
                (statement->owner_drops || program->function->return_type == TYPE_ARRAY ||
                 owned_record(program->function->return_shape))) {
                if (!internal_linux32_return_value(program, statement)) {
                    return INTERNAL_UNSUPPORTED;
                }
                internal_return(program, -1);
                return INTERNAL_RETURNS;
            }
#endif
#ifdef RAZUM_ARM64_ENCODER
            if (program->cpu == TARGET_CPU_ARM64 &&
                (statement->owner_drops != NULL || program->function->return_type == TYPE_ARRAY ||
                 owned_record(program->function->return_shape))) {
                if (!internal_arm64_return_value(program, statement)) {
                    return INTERNAL_UNSUPPORTED;
                }
                internal_return(program, -1);
                return INTERNAL_RETURNS;
            }
#endif
#ifdef RAZUM_RISCV64_ENCODER
            if (program->cpu == TARGET_CPU_RISCV64 &&
                (statement->owner_drops != NULL || program->function->return_type == TYPE_ARRAY ||
                 owned_record(program->function->return_shape))) {
                if (!internal_riscv64_return_value(program, statement)) {
                    return INTERNAL_UNSUPPORTED;
                }
                internal_return(program, -1);
                return INTERNAL_RETURNS;
            }
#endif
            if (value == NULL && program->cpu == TARGET_CPU_X64) {
                return INTERNAL_UNSUPPORTED;
            }
            if (value != NULL && value->kind == EXPRESSION_CALL && value->call.callee == NULL && value->call.target != NULL &&
                value->call.arguments.count == 0 && value->type == TYPE_INT &&
                (program->cpu == TARGET_CPU_X64 || (program->function->return_type == TYPE_INT && !value->call.target->is_library))) {
                int label = internal_function_label(program, value->call.target);
                if (program->optimize) {
                    tail_label = label;
                } else {
                    internal_call(program, label);
                }
            } else if (value != NULL) {
#ifdef RAZUM_ARM64_ENCODER
                if (program->cpu == TARGET_CPU_ARM64) {
                    if (!internal_arm64_value(program, value, program->function->return_type)) {
                        return INTERNAL_UNSUPPORTED;
                    }
                } else
#endif
#ifdef RAZUM_RISCV64_ENCODER
                if (program->cpu == TARGET_CPU_RISCV64) {
                    if (!internal_riscv64_value(program, value, program->function->return_type)) {
                        return INTERNAL_UNSUPPORTED;
                    }
                } else
#endif
#ifdef RAZUM_LINUX32_ENCODER
                if (linux32_cpu(program->cpu)) {
                    if (!internal_linux32_value(program, value, program->function->return_type)) {
                        return INTERNAL_UNSUPPORTED;
                    }
                } else
#endif
                if (!internal_expression(program, value)) {
                    return INTERNAL_UNSUPPORTED;
                }
            }
            internal_return(program, tail_label);
            return INTERNAL_RETURNS;
        }
        case STATEMENT_CALL:
#ifdef RAZUM_ARM64_ENCODER
            if (program->cpu == TARGET_CPU_ARM64) {
                if (statement->call->call.is_free) {
                    const Expression *argument = LIST_AT(statement->call->call.arguments, Expression, 0);
                    if (!internal_arm64_value(program, argument, TYPE_POINTER)) {
                        return INTERNAL_UNSUPPORTED;
                    }
                    internal_arm64_release(program, -1);
                    return INTERNAL_CONTINUES;
                }
                if (internal_print(program, statement->call)) {
                    return INTERNAL_CONTINUES;
                }
                if (owned_record(statement->call->shape)) {
                    return internal_arm64_record_call(program, statement->call, NULL, 0) ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
                }
                if (statement->call->call.is_print || !internal_arm64_call(program, statement->call)) {
                    return INTERNAL_UNSUPPORTED;
                }
                if (pointer_mode(statement->call->shape) == POINTER_OWNED) {
                    internal_arm64_release(program, -1);
                }
                return INTERNAL_CONTINUES;
            }
#endif
            if (internal_print(program, statement->call)) {
                return INTERNAL_CONTINUES;
            }
#ifdef RAZUM_LINUX32_ENCODER
            if (linux32_cpu(program->cpu)) {
                if (statement->call->call.is_free) {
                    const Expression *argument = LIST_AT(statement->call->call.arguments, Expression, 0);
                    if (!internal_linux32_value(program, argument, TYPE_POINTER)) {
                        return INTERNAL_UNSUPPORTED;
                    }
                    internal_linux32_release(program, -1);
                    return INTERNAL_CONTINUES;
                }
                if (owned_record(statement->call->shape)) {
                    return internal_linux32_record_call(program, statement->call, NULL, 0) ?
                           INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
                }
                if (!internal_linux32_call(program, statement->call)) {
                    return INTERNAL_UNSUPPORTED;
                }
                if (pointer_mode(statement->call->shape) == POINTER_OWNED) {
                    internal_linux32_release(program, -1);
                }
                return INTERNAL_CONTINUES;
            }
#endif
#ifdef RAZUM_RISCV64_ENCODER
            if (program->cpu == TARGET_CPU_RISCV64) {
                if (statement->call->call.is_free) {
                    const Expression *argument = LIST_AT(statement->call->call.arguments, Expression, 0);
                    if (!internal_riscv64_value(program, argument, TYPE_POINTER)) {
                        return INTERNAL_UNSUPPORTED;
                    }
                    internal_riscv64_release(program, -1);
                    return INTERNAL_CONTINUES;
                }
                if (owned_record(statement->call->shape)) {
                    return internal_riscv64_record_call(program, statement->call, NULL, 0) ?
                           INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
                }
                if (internal_riscv64_call(program, statement->call)) {
                    if (pointer_mode(statement->call->shape) == POINTER_OWNED) {
                        internal_riscv64_release(program, -1);
                    }
                    return INTERNAL_CONTINUES;
                }
                return INTERNAL_UNSUPPORTED;
            }
#endif
            return INTERNAL_UNSUPPORTED;
        default:
            return INTERNAL_UNSUPPORTED;
    }
}
#endif
