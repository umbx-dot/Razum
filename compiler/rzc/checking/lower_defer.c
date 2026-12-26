#include "checking/checking.h"

#include <stdio.h>

#include "common/arena.h"

typedef struct {
    Function *function;
    Statement **defers;
    int count;
    int capacity;
    int loop_base;
    int return_counter;
} DeferState;

static Statement *clone_statement(const Statement *source);

static Statement *clone_block(const Statement *source) {
    Statement *copy = new_statement(STATEMENT_BLOCK, source->line, source->column);
    for (int i = 0; i < source->block.count; i++) {
        arena_list_push(&copy->block, clone_statement(LIST_AT(source->block, Statement, i)));
    }
    return copy;
}

static Statement *clone_statement(const Statement *source) {
    if (source == NULL) {
        return NULL;
    }
    if (source->kind == STATEMENT_BLOCK) {
        return clone_block(source);
    }
    Statement *copy = new_statement(source->kind, source->line, source->column);
    *copy = *source;
    if (source->kind == STATEMENT_IF) {
        copy->if_statement.then_branch = clone_statement(source->if_statement.then_branch);
        copy->if_statement.else_branch = clone_statement(source->if_statement.else_branch);
    } else if (source->kind == STATEMENT_WHILE || source->kind == STATEMENT_DO) {
        copy->while_statement.body = clone_statement(source->while_statement.body);
    } else if (source->kind == STATEMENT_FOR) {
        copy->for_statement.body = clone_statement(source->for_statement.body);
    }
    return copy;
}

static void push_defer(DeferState *state, Statement *body) {
    if (state->count == state->capacity) {
        int next = state->capacity == 0 ? 8 : state->capacity * 2;
        Statement **items = arena_alloc((size_t)next * sizeof *items);
        for (int i = 0; i < state->count; i++) {
            items[i] = state->defers[i];
        }
        state->defers = items;
        state->capacity = next;
    }
    state->defers[state->count++] = body;
}

static void emit_defers_down_to(DeferState *state, PointerList *out, int target_base) {
    for (int i = state->count - 1; i >= target_base; i--) {
        arena_list_push(out, clone_statement(state->defers[i]));
    }
}

static bool has_any_defer(const Statement *statement) {
    if (statement == NULL) {
        return false;
    }
    switch (statement->kind) {
        case STATEMENT_DEFER:
            return true;
        case STATEMENT_BLOCK:
            for (int i = 0; i < statement->block.count; i++) {
                if (has_any_defer(LIST_AT(statement->block, Statement, i))) {
                    return true;
                }
            }
            return false;
        case STATEMENT_IF:
            return has_any_defer(statement->if_statement.then_branch) ||
                   has_any_defer(statement->if_statement.else_branch);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return has_any_defer(statement->while_statement.body);
        case STATEMENT_FOR:
            return has_any_defer(statement->for_statement.body);
        case STATEMENT_SWITCH:
            for (int i = 0; i < statement->switch_statement.cases.count; i++) {
                if (has_any_defer(LIST_AT(statement->switch_statement.cases, SwitchCase, i)->body)) {
                    return true;
                }
            }
            return false;
        default:
            return false;
    }
}

static void rewrite_block(DeferState *state, Statement *block);

static void rewrite_statement(DeferState *state, Statement *statement, PointerList *out) {
    if (statement == NULL) {
        return;
    }
    switch (statement->kind) {
        case STATEMENT_DEFER:
            push_defer(state, statement->defer_body);
            return;
        case STATEMENT_BLOCK:
            rewrite_block(state, statement);
            arena_list_push(out, statement);
            return;
        case STATEMENT_RETURN:
            if (state->count == 0) {
                arena_list_push(out, statement);
                return;
            }
            if (statement->return_value != NULL &&
                statement->return_value->kind != EXPRESSION_INT &&
                statement->return_value->kind != EXPRESSION_DOUBLE &&
                statement->return_value->kind != EXPRESSION_STRING) {
                char buffer[32];
                snprintf(buffer, sizeof buffer, "@defer_ret_%d", state->return_counter++);
                const char *temp_name = arena_copy_text(buffer, sizeof buffer - 1);
                Statement *decl = new_statement(STATEMENT_DECLARATION, statement->line, statement->column);
                decl->declaration.name = temp_name;
                decl->declaration.initial = statement->return_value;
                if (state->function->return_type != TYPE_VOID && state->function->return_type != TYPE_UNKNOWN &&
                    state->function->return_shape != NULL) {
                    Shape *copy = arena_alloc(sizeof *copy);
                    *copy = *state->function->return_shape;
                    decl->declaration.shape = copy;
                    decl->declaration.type = copy->kind;
                } else {
                    decl->declaration.type = TYPE_UNKNOWN;
                    decl->declaration.inferred = true;
                }
                arena_list_push(out, decl);
                Expression *ref = new_expression(EXPRESSION_NAME, statement->line, statement->column);
                ref->name.name = temp_name;
                statement->return_value = ref;
            }
            emit_defers_down_to(state, out, 0);
            arena_list_push(out, statement);
            return;
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE:
            emit_defers_down_to(state, out, state->loop_base);
            arena_list_push(out, statement);
            return;
        case STATEMENT_IF:
            if (statement->if_statement.then_branch != NULL) {
                rewrite_block(state, statement->if_statement.then_branch);
            }
            if (statement->if_statement.else_branch != NULL) {
                if (statement->if_statement.else_branch->kind == STATEMENT_BLOCK) {
                    rewrite_block(state, statement->if_statement.else_branch);
                } else {
                    PointerList single = {0};
                    rewrite_statement(state, statement->if_statement.else_branch, &single);
                    if (single.count == 1) {
                        statement->if_statement.else_branch = LIST_AT(single, Statement, 0);
                    }
                }
            }
            arena_list_push(out, statement);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO: {
            int previous_loop = state->loop_base;
            state->loop_base = state->count;
            rewrite_block(state, statement->while_statement.body);
            state->loop_base = previous_loop;
            arena_list_push(out, statement);
            return;
        }
        case STATEMENT_FOR: {
            int previous_loop = state->loop_base;
            state->loop_base = state->count;
            rewrite_block(state, statement->for_statement.body);
            state->loop_base = previous_loop;
            arena_list_push(out, statement);
            return;
        }
        case STATEMENT_SWITCH:
            for (int i = 0; i < statement->switch_statement.cases.count; i++) {
                rewrite_block(state, LIST_AT(statement->switch_statement.cases, SwitchCase, i)->body);
            }
            arena_list_push(out, statement);
            return;
        default:
            arena_list_push(out, statement);
            return;
    }
}

static void rewrite_block(DeferState *state, Statement *block) {
    if (block == NULL || block->kind != STATEMENT_BLOCK) {
        return;
    }
    int base = state->count;
    PointerList updated = {0};
    bool ends_jump = false;
    for (int i = 0; i < block->block.count; i++) {
        Statement *item = LIST_AT(block->block, Statement, i);
        ends_jump = item->kind == STATEMENT_RETURN || item->kind == STATEMENT_BREAK || item->kind == STATEMENT_CONTINUE;
        rewrite_statement(state, item, &updated);
    }
    if (!ends_jump && state->count > base) {
        emit_defers_down_to(state, &updated, base);
    }
    state->count = base;
    block->block = updated;
}

void lower_defer(Function *function) {
    if (function->body == NULL || !has_any_defer(function->body)) {
        return;
    }
    DeferState state = {.function = function};
    rewrite_block(&state, function->body);
}
