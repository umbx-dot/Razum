#include "analysis/analysis.h"

#include <stdlib.h>
#include <string.h>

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
