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
            return INTERNAL_CONTINUES;
        case STATEMENT_DECLARATION:
            return internal_store(program, statement->declaration.symbol, statement->declaration.initial, OP_ASSIGN)
                ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
        case STATEMENT_ASSIGNMENT: {
            const Expression *target = statement->assignment.target;
            return target->kind == EXPRESSION_NAME &&
                   internal_store(program, target->name.symbol, statement->assignment.value, statement->assignment.operator)
                ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
        }
        case STATEMENT_INCREMENT: {
            const Expression *target = statement->increment.target;
            Expression one = {.kind = EXPRESSION_INT, .type = TYPE_INT, .int_literal = {.value = 1, .literal_type = TYPE_INT}};
            Operator op = statement->increment.is_increment ? OP_ADD : OP_SUBTRACT;
            return target->kind == EXPRESSION_NAME && internal_store(program, target->name.symbol, &one, op)
                ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
        }
        case STATEMENT_IF:
            return internal_if(program, statement);
        case STATEMENT_WHILE:
        case STATEMENT_FOR:
            return internal_loop(program, statement);
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE: {
            int target = statement->kind == STATEMENT_BREAK ? program->loop_end : program->loop_continue;
            if (target == 0) {
                return INTERNAL_UNSUPPORTED;
            }
            internal_instruction(program, ENCODER_JUMP, target, 0);
            return INTERNAL_RETURNS;
        }
        case STATEMENT_RETURN: {
            const Expression *value = statement->return_value;
            if (value == NULL) {
                return INTERNAL_UNSUPPORTED;
            }
            if (value->kind == EXPRESSION_CALL && value->call.callee == NULL && value->call.target != NULL &&
                value->call.arguments.count == 0 && value->type == TYPE_INT) {
                int label = internal_function_label(program, value->call.target);
                if (program->optimize) {
                    if (program->frame != 0) {
                        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)program->frame);
                    }
                    internal_instruction(program, ENCODER_JUMP, label, 0);
                    return INTERNAL_RETURNS;
                }
                internal_call(program, label);
            } else if (!internal_expression(program, value)) {
                return INTERNAL_UNSUPPORTED;
            }
            if (program->frame != 0) {
                internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)program->frame);
            }
            internal_instruction(program, ENCODER_RET, 0, 0);
            return INTERNAL_RETURNS;
        }
        case STATEMENT_CALL:
            return internal_print(program, statement->call) ? INTERNAL_CONTINUES : INTERNAL_UNSUPPORTED;
        default:
            return INTERNAL_UNSUPPORTED;
    }
}
#endif
