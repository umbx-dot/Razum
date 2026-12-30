#include "analysis/analysis.h"

#include <stdlib.h>
#include <string.h>
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static unsigned loop_use_weight(unsigned weight) {
    if (weight == 0) {
        return 1;
    }
    return weight < 64 ? weight * 4 : weight;
}

static bool asm_contains_word(const char *text, const char *word) {
    if (text == NULL || word == NULL || word[0] == '\0') {
        return false;
    }
    size_t len = strlen(word);
    const char *cur = text;
    while ((cur = strstr(cur, word)) != NULL) {
        bool left_ok = cur == text || !((cur[-1] >= 'a' && cur[-1] <= 'z') || (cur[-1] >= 'A' && cur[-1] <= 'Z') ||
                                        (cur[-1] >= '0' && cur[-1] <= '9') || cur[-1] == '_');
        char after = cur[len];
        bool right_ok = !((after >= 'a' && after <= 'z') || (after >= 'A' && after <= 'Z') ||
                          (after >= '0' && after <= '9') || after == '_');
        if (left_ok && right_ok) {
            return true;
        }
        cur += len;
    }
    return false;
}

#ifdef RAZUM_NATIVE_FRONTEND
typedef struct {
    int32_t *from;
    int32_t *to;
    int32_t count;
    int32_t cap;
} DceEdgeBuf;

static int32_t dce_find_fn(const Program *program, const Function *fn) {
    for (int i = 0; i < program->functions.count; i++) {
        if (LIST_AT(program->functions, Function, i) == fn) {
            return (int32_t)i;
        }
    }
    return -1;
}

static int32_t dce_find_glob(const Program *program, const Symbol *sym) {
    for (int i = 0; i < program->globals.count; i++) {
        if (LIST_AT(program->globals, GlobalVariable, i)->symbol == sym) {
            return (int32_t)i;
        }
    }
    return -1;
}

static void dce_push_edge(DceEdgeBuf *buf, int32_t u, int32_t v) {
    if (u < 0 || v < 0) {
        return;
    }
    if (buf->count >= buf->cap) {
        int32_t ncap = buf->cap == 0 ? 64 : buf->cap * 2;
        int32_t *nf = realloc(buf->from, (size_t)ncap * sizeof *nf);
        if (nf == NULL) {
            return;
        }
        buf->from = nf;
        int32_t *nt = realloc(buf->to, (size_t)ncap * sizeof *nt);
        if (nt == NULL) {
            return;
        }
        buf->to = nt;
        buf->cap = ncap;
    }
    buf->from[buf->count] = u;
    buf->to[buf->count] = v;
    buf->count++;
}

static void dce_scan_expr(const Program *program, const Expression *expr, int32_t owner, DceEdgeBuf *buf) {
    if (expr == NULL) {
        return;
    }
    int32_t fn_count = (int32_t)program->functions.count;
    switch (expr->kind) {
        case EXPRESSION_FUNCTION:
            dce_push_edge(buf, owner, dce_find_fn(program, expr->function_value));
            return;
        case EXPRESSION_CALL:
            dce_scan_expr(program, expr->call.callee, owner, buf);
            for (int i = 0; i < expr->call.arguments.count; i++) {
                dce_scan_expr(program, LIST_AT(expr->call.arguments, Expression, i), owner, buf);
            }
            if (expr->call.target != NULL) {
                dce_push_edge(buf, owner, dce_find_fn(program, expr->call.target));
            }
            return;
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
        case EXPRESSION_DEREF:
            dce_scan_expr(program, expr->unary.operand, owner, buf);
            return;
        case EXPRESSION_BINARY:
            dce_scan_expr(program, expr->binary.left, owner, buf);
            dce_scan_expr(program, expr->binary.right, owner, buf);
            return;
        case EXPRESSION_CAST:
            dce_scan_expr(program, expr->cast.operand, owner, buf);
            return;
        case EXPRESSION_NAME:
            if (expr->name.symbol != NULL && expr->name.symbol->kind == SYMBOL_GLOBAL) {
                const Symbol *sym = expr->name.symbol;
                int32_t gi = dce_find_glob(program, sym);
                if (gi >= 0) {
                    dce_push_edge(buf, owner, fn_count + gi);
                }
                for (int g = 0; g < program->globals.count; g++) {
                    const GlobalVariable *var = LIST_AT(program->globals, GlobalVariable, g);
                    if (var->symbol != sym && strcmp(var->name, sym->name) == 0) {
                        dce_push_edge(buf, owner, fn_count + (int32_t)g);
                    }
                }
            }
            return;
        case EXPRESSION_INDEX:
            dce_scan_expr(program, expr->index.base, owner, buf);
            dce_scan_expr(program, expr->index.index, owner, buf);
            return;
        case EXPRESSION_FIELD:
            dce_scan_expr(program, expr->field.base, owner, buf);
            return;
        case EXPRESSION_NEW:
            dce_scan_expr(program, expr->allocation.count, owner, buf);
            return;
        case EXPRESSION_CONDITIONAL:
            dce_scan_expr(program, expr->conditional.condition, owner, buf);
            dce_scan_expr(program, expr->conditional.when_true, owner, buf);
            dce_scan_expr(program, expr->conditional.when_false, owner, buf);
            return;
        case EXPRESSION_LIST:
            for (int i = 0; i < expr->list.count; i++) {
                dce_scan_expr(program, LIST_AT(expr->list, Expression, i), owner, buf);
            }
            return;
        default:
            return;
    }
}

static void dce_scan_stmt(const Program *program, const Statement *stmt, int32_t owner, DceEdgeBuf *buf) {
    if (stmt == NULL) {
        return;
    }
    int32_t fn_count = (int32_t)program->functions.count;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                dce_scan_stmt(program, LIST_AT(stmt->block, Statement, i), owner, buf);
            }
            return;
        case STATEMENT_DECLARATION:
            dce_scan_expr(program, stmt->declaration.initial, owner, buf);
            return;
        case STATEMENT_ASSIGNMENT:
            dce_scan_expr(program, stmt->assignment.target, owner, buf);
            dce_scan_expr(program, stmt->assignment.value, owner, buf);
            return;
        case STATEMENT_INCREMENT:
            dce_scan_expr(program, stmt->increment.target, owner, buf);
            return;
        case STATEMENT_IF:
            dce_scan_expr(program, stmt->if_statement.condition, owner, buf);
            dce_scan_stmt(program, stmt->if_statement.then_branch, owner, buf);
            dce_scan_stmt(program, stmt->if_statement.else_branch, owner, buf);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            dce_scan_expr(program, stmt->while_statement.condition, owner, buf);
            dce_scan_stmt(program, stmt->while_statement.body, owner, buf);
            return;
        case STATEMENT_SWITCH:
            dce_scan_expr(program, stmt->switch_statement.value, owner, buf);
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                dce_scan_stmt(program, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, owner, buf);
            }
            return;
        case STATEMENT_FOR:
            dce_scan_stmt(program, stmt->for_statement.initial, owner, buf);
            dce_scan_expr(program, stmt->for_statement.condition, owner, buf);
            dce_scan_stmt(program, stmt->for_statement.step, owner, buf);
            dce_scan_stmt(program, stmt->for_statement.body, owner, buf);
            return;
        case STATEMENT_RETURN:
            dce_scan_expr(program, stmt->return_value, owner, buf);
            return;
        case STATEMENT_CALL:
            dce_scan_expr(program, stmt->call, owner, buf);
            return;
        case STATEMENT_ASM:
            if (stmt->asm_text != NULL) {
                for (int g = 0; g < program->globals.count; g++) {
                    const GlobalVariable *var = LIST_AT(program->globals, GlobalVariable, g);
                    if (asm_contains_word(stmt->asm_text, var->symbol->label) ||
                        (!var->is_library && asm_contains_word(stmt->asm_text, var->name))) {
                        dce_push_edge(buf, owner, fn_count + (int32_t)g);
                    }
                }
                for (int f = 0; f < program->functions.count; f++) {
                    const Function *fn = LIST_AT(program->functions, Function, f);
                    if (!fn->is_library && fn->body_checked && asm_contains_word(stmt->asm_text, fn->name)) {
                        dce_push_edge(buf, owner, (int32_t)f);
                    }
                }
            }
            return;
        default:
            return;
    }
}

static void apply_expr_effects(Expression *expression, bool optimize, unsigned weight) {
    if (expression == NULL) {
        return;
    }
    switch (expression->kind) {
        case EXPRESSION_CALL:
            apply_expr_effects(expression->call.callee, optimize, weight);
            for (int index = 0; index < expression->call.arguments.count; index++) {
                apply_expr_effects(LIST_AT(expression->call.arguments, Expression, index), optimize, weight);
            }
            if (optimize) {
                inline_small_call(expression);
            }
            return;
        case EXPRESSION_UNARY:
        case EXPRESSION_ADDRESS:
        case EXPRESSION_DEREF:
            apply_expr_effects(expression->unary.operand, optimize, weight);
            return;
        case EXPRESSION_BINARY:
            apply_expr_effects(expression->binary.left, optimize, weight);
            apply_expr_effects(expression->binary.right, optimize, weight);
            return;
        case EXPRESSION_CAST:
            apply_expr_effects(expression->cast.operand, optimize, weight);
            return;
        case EXPRESSION_NAME:
            if (expression->name.symbol != NULL && expression->name.symbol->kind != SYMBOL_GLOBAL) {
                expression->name.symbol->loop_uses += weight;
            }
            return;
        case EXPRESSION_INDEX: {
            Expression *base = expression->index.base;
            Expression *index = expression->index.index;
            const Symbol *base_symbol = base->kind == EXPRESSION_NAME ? base->name.symbol : NULL;
            const Symbol *index_symbol = index->kind == EXPRESSION_NAME ? index->name.symbol : NULL;
            int scale = shape_size(expression->shape);
            if (base_symbol != NULL && index_symbol != NULL &&
                (base->type == TYPE_POINTER || base->type == TYPE_STRING) &&
                base_symbol->kind != SYMBOL_GLOBAL && index_symbol->kind != SYMBOL_GLOBAL &&
                !base_symbol->address_taken && !index_symbol->address_taken &&
                (scale == 1 || scale == 2 || scale == 4 || scale == 8)) {
                weight *= 4;
            }
            apply_expr_effects(base, optimize, weight);
            apply_expr_effects(index, optimize, weight);
            return;
        }
        case EXPRESSION_FIELD:
            apply_expr_effects(expression->field.base, optimize, weight);
            return;
        case EXPRESSION_NEW:
            apply_expr_effects(expression->allocation.count, optimize, weight);
            return;
        case EXPRESSION_CONDITIONAL:
            apply_expr_effects(expression->conditional.condition, optimize, weight);
            apply_expr_effects(expression->conditional.when_true, optimize, weight);
            apply_expr_effects(expression->conditional.when_false, optimize, weight);
            return;
        case EXPRESSION_LIST:
            for (int index = 0; index < expression->list.count; index++) {
                apply_expr_effects(LIST_AT(expression->list, Expression, index), optimize, weight);
            }
            return;
        default:
            return;
    }
}

static void apply_stmt_effects(const Statement *statement, bool optimize, unsigned weight) {
    if (statement == NULL) {
        return;
    }
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            for (int index = 0; index < statement->block.count; index++) {
                apply_stmt_effects(LIST_AT(statement->block, Statement, index), optimize, weight);
            }
            return;
        case STATEMENT_DECLARATION:
            apply_expr_effects(statement->declaration.initial, optimize, weight);
            return;
        case STATEMENT_ASSIGNMENT:
            apply_expr_effects(statement->assignment.target, optimize, weight);
            apply_expr_effects(statement->assignment.value, optimize, weight);
            return;
        case STATEMENT_INCREMENT:
            apply_expr_effects(statement->increment.target, optimize, weight);
            return;
        case STATEMENT_IF:
            apply_expr_effects(statement->if_statement.condition, optimize, weight);
            apply_stmt_effects(statement->if_statement.then_branch, optimize, weight);
            apply_stmt_effects(statement->if_statement.else_branch, optimize, weight);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            weight = loop_use_weight(weight);
            apply_expr_effects(statement->while_statement.condition, optimize, weight);
            apply_stmt_effects(statement->while_statement.body, optimize, weight);
            return;
        case STATEMENT_SWITCH:
            apply_expr_effects(statement->switch_statement.value, optimize, weight);
            for (int index = 0; index < statement->switch_statement.cases.count; index++) {
                apply_stmt_effects(LIST_AT(statement->switch_statement.cases, SwitchCase, index)->body, optimize, weight);
            }
            return;
        case STATEMENT_FOR:
            apply_stmt_effects(statement->for_statement.initial, optimize, weight);
            weight = loop_use_weight(weight);
            apply_expr_effects(statement->for_statement.condition, optimize, weight);
            apply_stmt_effects(statement->for_statement.step, optimize, weight);
            apply_stmt_effects(statement->for_statement.body, optimize, weight);
            return;
        case STATEMENT_RETURN:
            apply_expr_effects(statement->return_value, optimize, weight);
            return;
        case STATEMENT_CALL:
            apply_expr_effects(statement->call, optimize, weight);
            return;
        default:
            return;
    }
}

void mark_used_functions(Program *program) {
    int32_t fn_count = (int32_t)program->functions.count;
    int32_t glob_count = (int32_t)program->globals.count;
    int32_t node_count = fn_count + glob_count;
    if (node_count <= 0) {
        return;
    }
    int32_t *used = calloc((size_t)node_count, sizeof *used);
    int32_t *head = malloc((size_t)node_count * sizeof *head);
    int32_t *queue = malloc((size_t)node_count * sizeof *queue);
    DceEdgeBuf edges = {0};
    for (int g = 0; g < glob_count; g++) {
        GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, g);
        if (variable->is_exported) {
            used[fn_count + g] = 1;
        }
        if (variable->initial != NULL) {
            dce_scan_expr(program, variable->initial, fn_count + (int32_t)g, &edges);
        }
    }
    bool has_entry = false;
    for (int f = 0; f < fn_count; f++) {
        Function *function = LIST_AT(program->functions, Function, f);
        if (function->is_exported || strcmp(function->name, "main") == 0 || strcmp(function->name, "DllMain") == 0) {
            has_entry = true;
            break;
        }
    }
    for (int f = 0; f < fn_count; f++) {
        Function *function = LIST_AT(program->functions, Function, f);
        if (function->is_exported || strcmp(function->name, "main") == 0 ||
            strcmp(function->name, "DllMain") == 0 || (!has_entry && !function->is_library)) {
            used[f] = 1;
        }
        if (function->body != NULL) {
            dce_scan_stmt(program, function->body, (int32_t)f, &edges);
        }
    }
    int32_t *next_edge = edges.count > 0 ? malloc((size_t)edges.count * sizeof *next_edge) : NULL;
    NativeDceGraphRequest req = {
        .node_count = node_count,
        .edge_count = edges.count,
        .edge_from = edges.from,
        .edge_to = edges.to,
        .used = used,
        .head = head,
        .next_edge = next_edge,
        .queue = queue,
    };
    rzc_analysis_mark_reachable(&req);
    for (int f = 0; f < fn_count; f++) {
        Function *function = LIST_AT(program->functions, Function, f);
        if (used[f] != 0) {
            function->is_used = true;
            apply_stmt_effects(function->body, program->optimize, 0);
        }
    }
    for (int g = 0; g < glob_count; g++) {
        GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, g);
        if (used[fn_count + g] != 0) {
            variable->symbol->is_used = true;
        }
    }
    free(next_edge);
    free(edges.from);
    free(edges.to);
    free(queue);
    free(head);
    free(used);
}
#else
static void mark_function(const Program *program, Function *function, bool optimize);
static void mark_expression(const Program *program, Expression *expression, bool optimize, unsigned weight);

static void mark_call(const Program *program, const Expression *call, bool optimize, unsigned weight) {
    mark_expression(program, call->call.callee, optimize, weight);
    for (int index = 0; index < call->call.arguments.count; index++) {
        mark_expression(program, LIST_AT(call->call.arguments, Expression, index), optimize, weight);
    }
    if (call->call.target != NULL) {
        mark_function(program, call->call.target, optimize);
    }
}

static void mark_expression(const Program *program, Expression *expression, bool optimize, unsigned weight) {
    if (expression == NULL) {
        return;
    }
    switch (expression->kind) {
        case EXPRESSION_FUNCTION:
            mark_function(program, expression->function_value, optimize);
            return;
        case EXPRESSION_CALL:
            mark_call(program, expression, optimize, weight);
            if (optimize) {
                inline_small_call(expression);
            }
            return;
        case EXPRESSION_UNARY:
            mark_expression(program, expression->unary.operand, optimize, weight);
            return;
        case EXPRESSION_BINARY:
            mark_expression(program, expression->binary.left, optimize, weight);
            mark_expression(program, expression->binary.right, optimize, weight);
            return;
        case EXPRESSION_CAST:
            mark_expression(program, expression->cast.operand, optimize, weight);
            return;
        case EXPRESSION_NAME:
            if (expression->name.symbol != NULL) {
                Symbol *symbol = expression->name.symbol;
                symbol->is_used = true;
                if (symbol->kind != SYMBOL_GLOBAL) {
                    symbol->loop_uses += weight;
                } else if (program != NULL) {
                    for (int g = 0; g < program->globals.count; g++) {
                        GlobalVariable *var = LIST_AT(program->globals, GlobalVariable, g);
                        if (var->symbol != symbol && strcmp(var->name, symbol->name) == 0) {
                            var->symbol->is_used = true;
                        }
                    }
                }
            }
            return;
        case EXPRESSION_INDEX: {
            Expression *base = expression->index.base;
            Expression *index = expression->index.index;
            const Symbol *base_symbol = base->kind == EXPRESSION_NAME ? base->name.symbol : NULL;
            const Symbol *index_symbol = index->kind == EXPRESSION_NAME ? index->name.symbol : NULL;
            int scale = shape_size(expression->shape);
            if (base_symbol != NULL && index_symbol != NULL &&
                (base->type == TYPE_POINTER || base->type == TYPE_STRING) &&
                base_symbol->kind != SYMBOL_GLOBAL && index_symbol->kind != SYMBOL_GLOBAL &&
                !base_symbol->address_taken && !index_symbol->address_taken &&
                (scale == 1 || scale == 2 || scale == 4 || scale == 8)) {
                weight *= 4;
            }
            mark_expression(program, base, optimize, weight);
            mark_expression(program, index, optimize, weight);
            return;
        }
        case EXPRESSION_FIELD:
            mark_expression(program, expression->field.base, optimize, weight);
            return;
        case EXPRESSION_ADDRESS:
        case EXPRESSION_DEREF:
            mark_expression(program, expression->unary.operand, optimize, weight);
            return;
        case EXPRESSION_NEW:
            mark_expression(program, expression->allocation.count, optimize, weight);
            return;
        case EXPRESSION_CONDITIONAL:
            mark_expression(program, expression->conditional.condition, optimize, weight);
            mark_expression(program, expression->conditional.when_true, optimize, weight);
            mark_expression(program, expression->conditional.when_false, optimize, weight);
            return;
        case EXPRESSION_LIST:
            for (int index = 0; index < expression->list.count; index++) {
                mark_expression(program, LIST_AT(expression->list, Expression, index), optimize, weight);
            }
            return;
        default:
            return;
    }
}

static void mark_asm_globals(const Program *program, const Statement *statement, bool optimize) {
    if (program == NULL || statement->asm_text == NULL) {
        return;
    }
    const char *text = statement->asm_text;
    for (int g = 0; g < program->globals.count; g++) {
        GlobalVariable *var = LIST_AT(program->globals, GlobalVariable, g);
        if (!var->symbol->is_used &&
            (asm_contains_word(text, var->symbol->label) ||
             (!var->is_library && asm_contains_word(text, var->name)))) {
            var->symbol->is_used = true;
        }
    }
    for (int f = 0; f < program->functions.count; f++) {
        Function *fn = LIST_AT(program->functions, Function, f);
        if (!fn->is_used && !fn->is_library && fn->body_checked && asm_contains_word(text, fn->name)) {
            mark_function(program, fn, optimize);
        }
    }
}

static void mark_statement(const Program *program, const Statement *statement, bool optimize, unsigned weight) {
    if (statement == NULL) {
        return;
    }
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            for (int index = 0; index < statement->block.count; index++) {
                mark_statement(program, LIST_AT(statement->block, Statement, index), optimize, weight);
            }
            return;
        case STATEMENT_DECLARATION:
            mark_expression(program, statement->declaration.initial, optimize, weight);
            return;
        case STATEMENT_ASSIGNMENT:
            mark_expression(program, statement->assignment.target, optimize, weight);
            mark_expression(program, statement->assignment.value, optimize, weight);
            return;
        case STATEMENT_INCREMENT:
            mark_expression(program, statement->increment.target, optimize, weight);
            return;
        case STATEMENT_IF:
            mark_expression(program, statement->if_statement.condition, optimize, weight);
            mark_statement(program, statement->if_statement.then_branch, optimize, weight);
            mark_statement(program, statement->if_statement.else_branch, optimize, weight);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            weight = loop_use_weight(weight);
            mark_expression(program, statement->while_statement.condition, optimize, weight);
            mark_statement(program, statement->while_statement.body, optimize, weight);
            return;
        case STATEMENT_SWITCH:
            mark_expression(program, statement->switch_statement.value, optimize, weight);
            for (int index = 0; index < statement->switch_statement.cases.count; index++) {
                mark_statement(program, LIST_AT(statement->switch_statement.cases, SwitchCase, index)->body, optimize, weight);
            }
            return;
        case STATEMENT_FOR:
            mark_statement(program, statement->for_statement.initial, optimize, weight);
            weight = loop_use_weight(weight);
            mark_expression(program, statement->for_statement.condition, optimize, weight);
            mark_statement(program, statement->for_statement.step, optimize, weight);
            mark_statement(program, statement->for_statement.body, optimize, weight);
            return;
        case STATEMENT_RETURN:
            mark_expression(program, statement->return_value, optimize, weight);
            return;
        case STATEMENT_CALL:
            mark_call(program, statement->call, optimize, weight);
            return;
        case STATEMENT_ASM:
            mark_asm_globals(program, statement, optimize);
            return;
        default:
            return;
    }
}

static void mark_function(const Program *program, Function *function, bool optimize) {
    if (function->is_used) {
        return;
    }
    function->is_used = true;
    mark_statement(program, function->body, optimize, 0);
}

void mark_used_functions(Program *program) {
    for (int index = 0; index < program->globals.count; index++) {
        GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, index);
        if (variable->is_exported) {
            variable->symbol->is_used = true;
        }
    }
    bool has_entry = false;
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        if (function->is_exported || strcmp(function->name, "main") == 0 || strcmp(function->name, "DllMain") == 0) {
            has_entry = true;
            break;
        }
    }
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        bool is_root = function->is_exported ||
                       strcmp(function->name, "main") == 0 ||
                       strcmp(function->name, "DllMain") == 0 ||
                       (!has_entry && !function->is_library);
        if (is_root) {
            mark_function(program, function, program->optimize);
        }
    }
    if (program->globals.count == 0) {
        return;
    }
    bool *marked = calloc((size_t)program->globals.count, sizeof *marked);
    bool changed = true;
    while (changed) {
        changed = false;
        for (int index = 0; index < program->globals.count; index++) {
            GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, index);
            if (!marked[index] && variable->symbol->is_used) {
                marked[index] = true;
                if (variable->initial != NULL) {
                    mark_expression(program, variable->initial, false, 0);
                    changed = true;
                }
            }
        }
    }
    free(marked);
}
#endif
