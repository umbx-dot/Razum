#include "analysis/inline_internal.h"

#include "common/arena.h"

static Symbol *map_symbol(const InlineCloner *c, Symbol *sym) {
    if (sym == NULL || sym->kind == SYMBOL_GLOBAL) {
        return sym;
    }
    for (int i = 0; i < c->map_count; i++) {
        if (c->map[i].from == sym) {
            return c->map[i].to;
        }
    }
    return sym;
}

Expression *inline_clone_expr(InlineCloner *c, const Expression *expr) {
    if (expr == NULL) {
        return NULL;
    }
    Expression *copy = arena_alloc(sizeof *copy);
    *copy = *expr;
    switch (expr->kind) {
        case EXPRESSION_NAME:
            copy->name.symbol = map_symbol(c, expr->name.symbol);
            break;
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
        case EXPRESSION_DEREF:
            copy->unary.operand = inline_clone_expr(c, expr->unary.operand);
            break;
        case EXPRESSION_BINARY:
            copy->binary.left = inline_clone_expr(c, expr->binary.left);
            copy->binary.right = inline_clone_expr(c, expr->binary.right);
            break;
        case EXPRESSION_CAST:
            copy->cast.operand = inline_clone_expr(c, expr->cast.operand);
            break;
        case EXPRESSION_INDEX:
            copy->index.base = inline_clone_expr(c, expr->index.base);
            copy->index.index = inline_clone_expr(c, expr->index.index);
            break;
        case EXPRESSION_FIELD:
            copy->field.base = inline_clone_expr(c, expr->field.base);
            break;
        case EXPRESSION_CONDITIONAL:
            copy->conditional.condition = inline_clone_expr(c, expr->conditional.condition);
            copy->conditional.when_true = inline_clone_expr(c, expr->conditional.when_true);
            copy->conditional.when_false = inline_clone_expr(c, expr->conditional.when_false);
            break;
        case EXPRESSION_CALL:
            copy->call.callee = inline_clone_expr(c, expr->call.callee);
            copy->call.arguments = (PointerList){0};
            for (int i = 0; i < expr->call.arguments.count; i++) {
                arena_list_push(&copy->call.arguments, inline_clone_expr(c, LIST_AT(expr->call.arguments, Expression, i)));
            }
            break;
        case EXPRESSION_LIST:
            copy->list = (PointerList){0};
            for (int i = 0; i < expr->list.count; i++) {
                arena_list_push(&copy->list, inline_clone_expr(c, LIST_AT(expr->list, Expression, i)));
            }
            break;
        case EXPRESSION_NEW:
            copy->allocation.count = inline_clone_expr(c, expr->allocation.count);
            break;
        default:
            break;
    }
    return copy;
}

static Statement *make_return_replacement(InlineCloner *c, const Statement *stmt) {
    Statement *block = new_statement(STATEMENT_BLOCK, c->call_line, c->call_col);
    if (c->ret_sym != NULL && stmt->return_value != NULL) {
        Expression *dst = new_expression(EXPRESSION_NAME, c->call_line, c->call_col);
        dst->name.name = c->ret_sym->name;
        dst->name.symbol = c->ret_sym;
        dst->type = c->ret_sym->type;
        dst->shape = c->ret_sym->shape;
        Statement *assign = new_statement(STATEMENT_ASSIGNMENT, c->call_line, c->call_col);
        assign->assignment.operator = OP_ASSIGN;
        assign->assignment.target = dst;
        assign->assignment.value = inline_clone_expr(c, stmt->return_value);
        arena_list_push(&block->block, assign);
    }
    if (c->use_break) {
        arena_list_push(&block->block, new_statement(STATEMENT_BREAK, c->call_line, c->call_col));
    }
    return block;
}

Statement *inline_clone_stmt(InlineCloner *c, const Statement *stmt) {
    if (stmt == NULL) {
        return NULL;
    }
    if (stmt->kind == STATEMENT_RETURN) {
        return make_return_replacement(c, stmt);
    }
    Statement *copy = arena_alloc(sizeof *copy);
    *copy = *stmt;
    copy->line = c->call_line;
    copy->column = c->call_col;
    copy->owner_drops = NULL;
    copy->extra_return_values = (PointerList){0};
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            copy->block = (PointerList){0};
            for (int i = 0; i < stmt->block.count; i++) {
                arena_list_push(&copy->block, inline_clone_stmt(c, LIST_AT(stmt->block, Statement, i)));
            }
            break;
        case STATEMENT_DECLARATION:
            copy->declaration.symbol = map_symbol(c, stmt->declaration.symbol);
            copy->declaration.initial = inline_clone_expr(c, stmt->declaration.initial);
            break;
        case STATEMENT_ASSIGNMENT:
            copy->assignment.target = inline_clone_expr(c, stmt->assignment.target);
            copy->assignment.value = inline_clone_expr(c, stmt->assignment.value);
            break;
        case STATEMENT_INCREMENT:
            copy->increment.target = inline_clone_expr(c, stmt->increment.target);
            break;
        case STATEMENT_IF:
            copy->if_statement.condition = inline_clone_expr(c, stmt->if_statement.condition);
            copy->if_statement.then_branch = inline_clone_stmt(c, stmt->if_statement.then_branch);
            copy->if_statement.else_branch = inline_clone_stmt(c, stmt->if_statement.else_branch);
            break;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            copy->while_statement.condition = inline_clone_expr(c, stmt->while_statement.condition);
            copy->while_statement.body = inline_clone_stmt(c, stmt->while_statement.body);
            break;
        case STATEMENT_FOR:
            copy->for_statement.initial = inline_clone_stmt(c, stmt->for_statement.initial);
            copy->for_statement.condition = inline_clone_expr(c, stmt->for_statement.condition);
            copy->for_statement.step = inline_clone_stmt(c, stmt->for_statement.step);
            copy->for_statement.body = inline_clone_stmt(c, stmt->for_statement.body);
            break;
        case STATEMENT_SWITCH:
            copy->switch_statement.value = inline_clone_expr(c, stmt->switch_statement.value);
            copy->switch_statement.cases = (PointerList){0};
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
                SwitchCase *nc = arena_alloc(sizeof *nc);
                *nc = *sc;
                nc->body = inline_clone_stmt(c, sc->body);
                arena_list_push(&copy->switch_statement.cases, nc);
            }
            break;
        case STATEMENT_CALL:
            copy->call = inline_clone_expr(c, stmt->call);
            break;
        default:
            break;
    }
    return copy;
}
