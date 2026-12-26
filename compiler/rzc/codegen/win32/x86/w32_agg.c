#include "codegen/win32/x86/w32_internal.h"

void w32_emit_init_agg(W32Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init) {
    TextBuffer *c = &ctx->code;
    int sz = shape_size(shape);
    for (int off = 0; off < sz; off += 4) {
        w32_lea_ebp(c, 1, base_off + off);
        w32_b1(c, 0xC7); w32_b1(c, 0x01); w32_b4(c, 0);
    }
    if (init == NULL) {
        return;
    }
    if (init->kind == EXPRESSION_LIST) {
        if (shape->kind == TYPE_STRUCT) {
            for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
                const Field *f = LIST_AT(shape->structure->fields, Field, i);
                const Expression *item = LIST_AT(init->list, Expression, i);
                if (is_aggregate(f->shape->kind)) {
                    w32_emit_init_agg(ctx, base_off + f->offset, f->shape, item);
                } else {
                    w32_emit_expr(ctx, item);
                    w32_emit_cast(ctx, item->type, f->shape->kind);
                    w32_lea_ebp(c, 1, base_off + f->offset);
                    w32_store_at_ecx(c, f->shape->kind);
                }
            }
        } else if (shape->kind == TYPE_ARRAY) {
            int esize = shape_size(shape->element);
            for (int i = 0; i < init->list.count; i++) {
                const Expression *item = LIST_AT(init->list, Expression, i);
                if (is_aggregate(shape->element->kind)) {
                    w32_emit_init_agg(ctx, base_off + i * esize, shape->element, item);
                } else {
                    w32_emit_expr(ctx, item);
                    w32_emit_cast(ctx, item->type, shape->element->kind);
                    w32_lea_ebp(c, 1, base_off + i * esize);
                    w32_store_at_ecx(c, shape->element->kind);
                }
            }
        }
        return;
    }
    if (init->kind == EXPRESSION_NEW && shape->kind == TYPE_ARRAY) {
        w32_emit_expr(ctx, init->allocation.count);
        w32_b1(c, 0x50);
        w32_b1(c, 0x69); w32_b1(c, 0xC0); w32_b4(c, (uint32_t)shape_size(init->allocation.element));
        w32_b1(c, 0x50);
        w32_call_label(ctx, ctx->rt_alloc);
        w32_add_esp(c, 4);
        w32_lea_ebp(c, 1, base_off);
        w32_b1(c, 0x89); w32_b1(c, 0x01);
        w32_b1(c, 0x58);
        w32_b1(c, 0x89); w32_b1(c, 0x41); w32_b1(c, 0x08);
    }
}

void w32_emit_assign(W32Ctx *ctx, const Expression *target, Operator op, const Expression *rhs) {
    TextBuffer *c = &ctx->code;
    w32_emit_addr(ctx, target);
    w32_b1(c, 0x50);
    if (op == OP_ASSIGN) {
        w32_emit_expr(ctx, rhs);
        w32_emit_cast(ctx, rhs->type, target->type);
    } else {
        Expression fake = {.kind = EXPRESSION_BINARY, .type = target->type};
        fake.binary.operator = op;
        fake.binary.operation = target->type;
        fake.binary.left = (Expression *)target;
        fake.binary.right = (Expression *)rhs;
        w32_emit_binary(ctx, &fake);
    }
    w32_b1(c, 0x59);
    w32_store_at_ecx(c, target->type);
}
