#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include "codegen/codegen.h"

bool internal_arm64_place(InternalProgram *program, const Expression *value) {
    switch (value->kind) {
        case EXPRESSION_FUNCTION:
            return internal_arm64_expression(program, value);
        case EXPRESSION_NAME: {
            const Symbol *symbol = value->name.symbol;
            if (symbol->kind == SYMBOL_GLOBAL) {
                return internal_arm64_global(program, symbol);
            }
            int offset = internal_local(program, symbol);
            if (offset < 0) {
                return false;
            }
            if (symbol->is_reference) {
                internal_arm64_stack(program, true, ENCODER_RAX, offset, 8, false);
            } else {
                internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
            }
            return true;
        }
        case EXPRESSION_DEREF:
            return internal_arm64_value(program, value->unary.operand, TYPE_POINTER);
        case EXPRESSION_FIELD: {
            const Expression *base = value->field.base;
            if (value->field.field == NULL ||
                !(base->type == TYPE_POINTER ? internal_arm64_expression(program, base) : internal_arm64_place(program, base))) {
                return false;
            }
            int offset = value->field.field->offset;
            if (offset != 0) {
                internal_arm64_immediate(program, ENCODER_RCX, (uint64_t)offset);
                internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
            }
            return true;
        }
        case EXPRESSION_INDEX: {
            const Expression *base = value->index.base;
            int size = internal_arm64_storage(value->shape, false);
            if (size <= 0 || program->spills == 32 || !internal_arm64_expression(program, value->index.index)) {
                return false;
            }
            bool check = value->index.needs_bounds_check && !index_range_covers(program->index_range, value);
            if (program->optimize && !check && base->type == TYPE_ARRAY && base->kind == EXPRESSION_NAME &&
                !base->name.moves_owner && internal_arm64_storage(base->shape, true) >= 0) {
                internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RAX);
                if (!internal_arm64_place(program, base)) {
                    return false;
                }
                internal_instruction(program, ENCODER_ARM64_SCALED_ADD, 0, (uint32_t)size);
                return true;
            }
            internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
            program->spills++;
            bool supported = base->type == TYPE_ARRAY ? internal_arm64_array(program, base) :
                             (base->type == TYPE_POINTER || base->type == TYPE_STRING) && internal_arm64_expression(program, base);
            program->spills--;
            if (!supported) {
                return false;
            }
            internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
            if (check) {
                internal_arm64_bounds(program, ENCODER_RCX, ENCODER_RDX, ENCODER_ABOVE_EQUAL);
            }
            internal_instruction(program, ENCODER_ARM64_SCALED_ADD, 0, (uint32_t)size);
            return true;
        }
        default:
            return false;
    }
}
#endif
