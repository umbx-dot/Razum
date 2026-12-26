#include "codegen/pairwise_double_loop_internal.h"

void pairwise_emit_packed_op(FunctionContext *context, bool avx, int width, Operator op, int dst, int left, int right) {
    const char *p = pairwise_reg_prefix(avx, width);
    const char *name = op == OP_ADD ? "addpd" : op == OP_SUBTRACT ? "subpd" : op == OP_MULTIPLY ? "mulpd" : "divpd";
    if (avx) {
        emit(context, "v%s %s%d, %s%d, %s%d", name, p, dst, p, left, p, right);
    } else {
        if (dst != left) {
            emit(context, "movapd xmm%d, xmm%d", dst, left);
        }
        emit(context, "%s xmm%d, xmm%d", name, dst, right);
    }
}

void pairwise_emit_expr(FunctionContext *context, const PairwiseDoubleLoop *loop, PairwiseRegs *regs,
                        const PairBatch *batch, const Expression *expr, int dst_slot) {
    int dst = regs->pool[dst_slot];
    const char *p = pairwise_reg_prefix(loop->avx, batch->width);
    switch (expr->kind) {
        case EXPRESSION_DOUBLE:
            pairwise_broadcast_literal(context, loop->avx, batch->width, expr->double_literal, dst);
            return;
        case EXPRESSION_NAME: {
            int src = pairwise_named_phys_reg(loop, regs, expr);
            if (src >= 0 && src != dst) {
                emit(context, loop->avx ? "vmovapd %s%d, %s%d" : "movapd %s%d, %s%d", p, dst, p, src);
            }
            return;
        }
        case EXPRESSION_INDEX: {
            const Symbol *base = expr->index.base->name.symbol;
            bool use_j = expr->index.index->name.symbol == loop->inner_index;
            int scratch_slot = pairwise_find_free_slot(regs, dst_slot);
            pairwise_load_lanes(context, loop->avx, batch->width, base->label,
                                use_j ? batch->j_idx : batch->i_idx, dst, regs->pool[scratch_slot]);
            return;
        }
        case EXPRESSION_UNARY: {
            int src = pairwise_named_phys_reg(loop, regs, expr->unary.operand);
            int op_reg = src;
            if (op_reg < 0) {
                pairwise_emit_expr(context, loop, regs, batch, expr->unary.operand, dst_slot);
                op_reg = dst;
            }
            int scratch_slot = pairwise_find_free_slot(regs, dst_slot);
            int scratch = regs->pool[scratch_slot];
            pairwise_broadcast_literal(context, loop->avx, batch->width, -0.0, scratch);
            if (loop->avx) {
                emit(context, "vxorpd %s%d, %s%d, %s%d", p, dst, p, op_reg, p, scratch);
            } else {
                if (dst != op_reg) {
                    emit(context, "movapd xmm%d, xmm%d", dst, op_reg);
                }
                emit(context, "xorpd xmm%d, xmm%d", dst, scratch);
            }
            return;
        }
        case EXPRESSION_CALL: {
            const Expression *arg = LIST_AT(expr->call.arguments, Expression, 0);
            int src = pairwise_named_phys_reg(loop, regs, arg);
            if (src >= 0) {
                emit(context, loop->avx ? "vsqrtpd %s%d, %s%d" : "sqrtpd %s%d, %s%d", p, dst, p, src);
            } else {
                pairwise_emit_expr(context, loop, regs, batch, arg, dst_slot);
                emit(context, loop->avx ? "vsqrtpd %s%d, %s%d" : "sqrtpd %s%d, %s%d", p, dst, p, dst);
            }
            return;
        }
        case EXPRESSION_BINARY: {
            Operator op = expr->binary.operator;
            if (loop->avx && (op == OP_ADD || op == OP_SUBTRACT)) {
                const Expression *right = expr->binary.right;
                const Expression *left = expr->binary.left;
                if (right->kind == EXPRESSION_BINARY && right->binary.operator == OP_MULTIPLY) {
                    int ml = pairwise_named_phys_reg(loop, regs, right->binary.left);
                    int mr = pairwise_named_phys_reg(loop, regs, right->binary.right);
                    if (ml >= 0 && mr >= 0) {
                        int ln = pairwise_named_phys_reg(loop, regs, left);
                        if (ln >= 0) {
                            if (ln != dst) {
                                emit(context, "vmovapd %s%d, %s%d", p, dst, p, ln);
                            }
                        } else {
                            pairwise_emit_expr(context, loop, regs, batch, left, dst_slot);
                        }
                        emit(context, "%s %s%d, %s%d, %s%d",
                             op == OP_ADD ? "vfmadd231pd" : "vfnmadd231pd", p, dst, p, ml, p, mr);
                        return;
                    }
                }
                if (op == OP_ADD && left->kind == EXPRESSION_BINARY && left->binary.operator == OP_MULTIPLY) {
                    int ml = pairwise_named_phys_reg(loop, regs, left->binary.left);
                    int mr = pairwise_named_phys_reg(loop, regs, left->binary.right);
                    if (ml >= 0 && mr >= 0) {
                        int rn = pairwise_named_phys_reg(loop, regs, right);
                        if (rn >= 0) {
                            if (rn != dst) {
                                emit(context, "vmovapd %s%d, %s%d", p, dst, p, rn);
                            }
                        } else {
                            pairwise_emit_expr(context, loop, regs, batch, right, dst_slot);
                        }
                        emit(context, "vfmadd231pd %s%d, %s%d, %s%d", p, dst, p, ml, p, mr);
                        return;
                    }
                }
            }
            int l_named = pairwise_named_phys_reg(loop, regs, expr->binary.left);
            int r_named = pairwise_named_phys_reg(loop, regs, expr->binary.right);
            if (l_named >= 0 && r_named >= 0) {
                pairwise_emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, l_named, r_named);
                return;
            }
            int saved_live = regs->reg_live[dst_slot];
            regs->reg_live[dst_slot] = true;
            if (l_named >= 0 && loop->avx) {
                pairwise_emit_expr(context, loop, regs, batch, expr->binary.right, dst_slot);
                pairwise_emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, l_named, dst);
            } else if (l_named >= 0) {
                int rhs_slot = pairwise_find_free_slot(regs, dst_slot);
                regs->reg_live[rhs_slot] = true;
                pairwise_emit_expr(context, loop, regs, batch, expr->binary.right, rhs_slot);
                pairwise_emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, l_named, regs->pool[rhs_slot]);
                regs->reg_live[rhs_slot] = false;
            } else if (r_named >= 0) {
                pairwise_emit_expr(context, loop, regs, batch, expr->binary.left, dst_slot);
                pairwise_emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, dst, r_named);
            } else {
                pairwise_emit_expr(context, loop, regs, batch, expr->binary.left, dst_slot);
                int rhs_slot = pairwise_find_free_slot(regs, dst_slot);
                regs->reg_live[rhs_slot] = true;
                pairwise_emit_expr(context, loop, regs, batch, expr->binary.right, rhs_slot);
                pairwise_emit_packed_op(context, loop->avx, batch->width, expr->binary.operator, dst, dst, regs->pool[rhs_slot]);
                regs->reg_live[rhs_slot] = false;
            }
            regs->reg_live[dst_slot] = saved_live;
            return;
        }
        default:
            return;
    }
}
