#include "codegen/codegen.h"

typedef struct {
    LiveInterval *items;
    int count;
    int pos;
    int loop_weight;
} IntervalScan;

static bool fits_register(const Symbol *symbol) {
    ValueType type = symbol->type;
    bool is_scalar = is_integer(type) || type == TYPE_BOOL || type == TYPE_POINTER ||
                     type == TYPE_STRING || type == TYPE_FUNCTION || is_floating(type);
    return is_scalar && !symbol->address_taken && !symbol->is_reference && symbol->length_label == NULL;
}

static bool keep_tail_parameter(const Function *function, const Symbol *symbol) {
    ValueType result = function->return_type;
    return symbol->kind == SYMBOL_PARAMETER && function->parameters.count == 1 &&
           (symbol->type == TYPE_LONG || symbol->type == TYPE_ULONG) && (result == TYPE_LONG || result == TYPE_ULONG);
}

static void touch_symbol(IntervalScan *scan, const Symbol *sym) {
    if (sym == NULL || sym->kind == SYMBOL_GLOBAL) {
        return;
    }
    for (int i = 0; i < scan->count; i++) {
        if (scan->items[i].symbol == sym) {
            if (scan->items[i].start < 0) {
                scan->items[i].start = scan->pos;
            }
            if (scan->pos > scan->items[i].end) {
                scan->items[i].end = scan->pos;
            }
            if (scan->items[i].weight < 100000000) {
                scan->items[i].weight += scan->loop_weight;
            }
            return;
        }
    }
}

static void scan_expr(IntervalScan *scan, const Expression *expr) {
    if (expr == NULL) {
        return;
    }
    switch (expr->kind) {
        case EXPRESSION_NAME:
            touch_symbol(scan, expr->name.symbol);
            return;
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
        case EXPRESSION_DEREF:
            scan_expr(scan, expr->unary.operand);
            return;
        case EXPRESSION_BINARY:
            scan_expr(scan, expr->binary.left);
            scan_expr(scan, expr->binary.right);
            return;
        case EXPRESSION_CAST:
            scan_expr(scan, expr->cast.operand);
            return;
        case EXPRESSION_INDEX:
            scan_expr(scan, expr->index.base);
            scan_expr(scan, expr->index.index);
            return;
        case EXPRESSION_FIELD:
            scan_expr(scan, expr->field.base);
            return;
        case EXPRESSION_CONDITIONAL:
            scan_expr(scan, expr->conditional.condition);
            scan_expr(scan, expr->conditional.when_true);
            scan_expr(scan, expr->conditional.when_false);
            return;
        case EXPRESSION_CALL:
            scan_expr(scan, expr->call.callee);
            for (int i = 0; i < expr->call.arguments.count; i++) {
                scan_expr(scan, LIST_AT(expr->call.arguments, Expression, i));
            }
            return;
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                scan_expr(scan, LIST_AT(expr->list, Expression, i));
            }
            return;
        case EXPRESSION_NEW:
            scan_expr(scan, expr->allocation.count);
            return;
        default:
            return;
    }
}

static void extend_loop_intervals(IntervalScan *scan, int loop_start, int loop_end) {
    for (int i = 0; i < scan->count; i++) {
        if (scan->items[i].start >= 0 && scan->items[i].start < loop_start &&
            scan->items[i].end >= loop_start && scan->items[i].end < loop_end) {
            scan->items[i].end = loop_end;
        }
    }
}

static void scan_stmt(IntervalScan *scan, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    scan->pos++;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                scan_stmt(scan, LIST_AT(stmt->block, Statement, i));
            }
            break;
        case STATEMENT_DECLARATION:
            scan_expr(scan, stmt->declaration.initial);
            touch_symbol(scan, stmt->declaration.symbol);
            break;
        case STATEMENT_ASSIGNMENT:
            scan_expr(scan, stmt->assignment.value);
            scan_expr(scan, stmt->assignment.target);
            break;
        case STATEMENT_INCREMENT:
            scan_expr(scan, stmt->increment.target);
            break;
        case STATEMENT_IF:
            scan_expr(scan, stmt->if_statement.condition);
            scan_stmt(scan, stmt->if_statement.then_branch);
            scan_stmt(scan, stmt->if_statement.else_branch);
            break;
        case STATEMENT_WHILE:
        case STATEMENT_DO: {
            int lstart = scan->pos;
            int prev_w = scan->loop_weight;
            scan->loop_weight = prev_w < 1000 ? prev_w * 10 : prev_w;
            scan_expr(scan, stmt->while_statement.condition);
            scan_stmt(scan, stmt->while_statement.body);
            scan_expr(scan, stmt->while_statement.condition);
            scan->loop_weight = prev_w;
            extend_loop_intervals(scan, lstart, scan->pos);
            break;
        }
        case STATEMENT_FOR: {
            scan_stmt(scan, stmt->for_statement.initial);
            int lstart = scan->pos;
            int prev_w = scan->loop_weight;
            scan->loop_weight = prev_w < 1000 ? prev_w * 10 : prev_w;
            scan_expr(scan, stmt->for_statement.condition);
            scan_stmt(scan, stmt->for_statement.body);
            scan_stmt(scan, stmt->for_statement.step);
            scan_expr(scan, stmt->for_statement.condition);
            scan->loop_weight = prev_w;
            extend_loop_intervals(scan, lstart, scan->pos);
            break;
        }
        case STATEMENT_SWITCH:
            scan_expr(scan, stmt->switch_statement.value);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                scan_stmt(scan, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body);
            }
            break;
        case STATEMENT_RETURN:
            scan_expr(scan, stmt->return_value);
            break;
        case STATEMENT_CALL:
            scan_expr(scan, stmt->call);
            break;
        case STATEMENT_MULTI_BIND:
            scan_expr(scan, stmt->multi_bind.call);
            break;
        case STATEMENT_DEFER:
            scan_stmt(scan, stmt->defer_body);
            break;
        default:
            break;
    }
    for (const OwnerDrop *d = stmt->owner_drops; d != NULL; d = d->next) {
        touch_symbol(scan, d->symbol);
    }
}

int compute_live_intervals(const Function *function, LiveInterval *out, int cap) {
    int count = 0;
    for (int i = 0; i < function->parameters.count && count < cap; i++) {
        Symbol *s = LIST_AT(function->parameters, Parameter, i)->symbol;
        if (s != NULL && fits_register(s)) {
            out[count++] = (LiveInterval){
                .symbol = s, .start = 0, .end = 0, .weight = s->loop_uses + 1,
                .is_float = is_floating(s->type), .pinned = keep_tail_parameter(function, s),
            };
        }
    }
    for (int i = 0; i < function->locals.count && count < cap; i++) {
        Symbol *s = LIST_AT(function->locals, Symbol, i);
        if (s != NULL && fits_register(s)) {
            out[count++] = (LiveInterval){
                .symbol = s, .start = -1, .end = -1, .weight = s->loop_uses,
                .is_float = is_floating(s->type), .pinned = false,
            };
        }
    }
    IntervalScan scan = {.items = out, .count = count, .pos = 1, .loop_weight = 1};
    scan_stmt(&scan, function->body);
    int end_all = scan.pos + 1;
    for (int i = 0; i < count; i++) {
        if (out[i].pinned || owns_storage(out[i].symbol->shape) || function->has_managed_values) {
            if (out[i].start < 0) {
                out[i].start = 0;
            }
            out[i].end = end_all;
        }
    }
    return count;
}
