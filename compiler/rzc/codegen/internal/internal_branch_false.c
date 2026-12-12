#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_branch_false(InternalProgram *program, const Expression *value, int label) {
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64) {
        if (!internal_arm64_expression(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_EQUAL);
        return true;
    }
#endif
    if (value->kind == EXPRESSION_BINARY && value->binary.operation == TYPE_INT) {
        int condition = internal_condition(value->binary.operator);
        if (condition >= 0) {
            if (!internal_pair(program, value->binary.left, value->binary.right)) {
                return false;
            }
            internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_JUMP_IF, label, (uint32_t)condition ^ 1);
            return true;
        }
    }
    if ((value->type != TYPE_INT && value->type != TYPE_BOOL) || !internal_expression(program, value)) {
        return false;
    }
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_EQUAL);
    return true;
}
#endif
