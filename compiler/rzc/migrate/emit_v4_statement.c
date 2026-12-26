#include "migrate/migrate.h"

static bool block_has_declaration(const Statement *block) {
    for (int i = 0; i < block->block.count; i++) {
        if (LIST_AT(block->block, Statement, i)->kind == STATEMENT_DECLARATION) {
            return true;
        }
    }
    return false;
}

static bool is_literal_true(const Expression *expression) {
    return expression != NULL && expression->kind == EXPRESSION_INT &&
           expression->int_literal.literal_type == TYPE_BOOL && expression->int_literal.value != 0;
}

static const char *assignment_operator_text(Operator op) {
    switch (op) {
        case OP_ASSIGN:
            return "=";
        case OP_ADD:
            return "+=";
        case OP_SUBTRACT:
            return "-=";
        case OP_MULTIPLY:
            return "*=";
        case OP_DIVIDE:
            return "/=";
        case OP_REMAINDER:
            return "%=";
        case OP_BIT_AND:
            return "&=";
        case OP_BIT_OR:
            return "|=";
        case OP_BIT_XOR:
            return "^=";
        case OP_SHIFT_LEFT:
            return "<<=";
        case OP_SHIFT_RIGHT:
            return ">>=";
        default:
            return "=";
    }
}

void emit_v4_simple_inline(TextBuffer *out, const Statement *statement) {
    if (statement == NULL) {
        return;
    }
    switch (statement->kind) {
        case STATEMENT_DECLARATION:
            if (statement->declaration.inferred) {
                text_append(out, statement->declaration.name);
                text_append(out, " := ");
                emit_v4_initializer(out, statement->declaration.initial, statement->declaration.shape, true);
            } else if (statement->declaration.initial != NULL && v4_shape_is_simple_cast(statement->declaration.shape)) {
                text_append(out, statement->declaration.name);
                text_append(out, " := ");
                if (statement->declaration.shape->kind == TYPE_LONG &&
                    statement->declaration.initial->kind == EXPRESSION_INT &&
                    statement->declaration.initial->int_literal.literal_type == TYPE_UNKNOWN) {
                    emit_v4_expression(out, statement->declaration.initial, 0);
                } else {
                    emit_v4_shape(out, statement->declaration.shape);
                    text_append(out, "(");
                    emit_v4_expression(out, statement->declaration.initial, 0);
                    text_append(out, ")");
                }
            } else {
                text_append(out, "var ");
                text_append(out, statement->declaration.name);
                text_append(out, " ");
                emit_v4_shape(out, statement->declaration.shape);
                if (statement->declaration.initial != NULL) {
                    text_append(out, " = ");
                    emit_v4_initializer(out, statement->declaration.initial, statement->declaration.shape, false);
                }
            }
            break;
        case STATEMENT_ASSIGNMENT:
            emit_v4_expression(out, statement->assignment.target, 0);
            text_append(out, " ");
            text_append(out, assignment_operator_text(statement->assignment.operator));
            text_append(out, " ");
            emit_v4_expression(out, statement->assignment.value, 0);
            break;
        case STATEMENT_INCREMENT:
            emit_v4_expression(out, statement->increment.target, 12);
            text_append(out, statement->increment.is_increment ? "++" : "--");
            break;
        case STATEMENT_CALL:
            emit_v4_expression(out, statement->call, 0);
            break;
        default:
            break;
    }
}

void emit_v4_block_body(TextBuffer *out, const Statement *block, int indent) {
    if (block == NULL) {
        return;
    }
    if (block->kind != STATEMENT_BLOCK) {
        emit_v4_statement(out, block, indent);
        return;
    }
    for (int i = 0; i < block->block.count; i++) {
        emit_v4_statement(out, LIST_AT(block->block, Statement, i), indent);
    }
}

static void emit_v4_if(TextBuffer *out, const Statement *statement, int indent, bool is_else_if) {
    if (!is_else_if) {
        emit_v4_indent(out, indent);
    }
    text_append(out, "if ");
    emit_v4_expression(out, statement->if_statement.condition, 0);
    text_append(out, " {\n");
    emit_v4_block_body(out, statement->if_statement.then_branch, indent + 1);
    emit_v4_indent(out, indent);
    text_append(out, "}");
    if (statement->if_statement.else_branch != NULL) {
        if (statement->if_statement.else_branch->kind == STATEMENT_IF) {
            text_append(out, " else ");
            emit_v4_if(out, statement->if_statement.else_branch, indent, true);
            return;
        }
        text_append(out, " else {\n");
        emit_v4_block_body(out, statement->if_statement.else_branch, indent + 1);
        emit_v4_indent(out, indent);
        text_append(out, "}");
    }
    text_append(out, "\n");
}

void emit_v4_statement(TextBuffer *out, const Statement *statement, int indent) {
    if (statement == NULL) {
        return;
    }
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            if (statement->is_unsafe && !block_has_declaration(statement)) {
                emit_v4_block_body(out, statement, indent);
                return;
            }
            emit_v4_indent(out, indent);
            text_append(out, "{\n");
            emit_v4_block_body(out, statement, indent + 1);
            emit_v4_indent(out, indent);
            text_append(out, "}\n");
            return;
        case STATEMENT_DECLARATION:
            emit_v4_indent(out, indent);
            if (statement->declaration.is_const) {
                text_append(out, "const ");
                text_append(out, statement->declaration.name);
                text_append(out, " ");
                emit_v4_shape(out, statement->declaration.shape);
                text_append(out, " = ");
                emit_v4_initializer(out, statement->declaration.initial, statement->declaration.shape, false);
            } else if (statement->declaration.inferred && statement->declaration.is_readonly) {
                text_append(out, "const ");
                text_append(out, statement->declaration.name);
                text_append(out, " = ");
                emit_v4_initializer(out, statement->declaration.initial, statement->declaration.shape, true);
            } else if (statement->declaration.inferred) {
                text_append(out, statement->declaration.name);
                text_append(out, " := ");
                emit_v4_initializer(out, statement->declaration.initial, statement->declaration.shape, true);
            } else {
                text_append(out, "var ");
                text_append(out, statement->declaration.name);
                text_append(out, " ");
                emit_v4_shape(out, statement->declaration.shape);
                if (statement->declaration.initial != NULL) {
                    text_append(out, " = ");
                    emit_v4_initializer(out, statement->declaration.initial, statement->declaration.shape, false);
                }
            }
            text_append(out, "\n");
            return;
        case STATEMENT_ASSIGNMENT:
        case STATEMENT_INCREMENT:
        case STATEMENT_CALL:
            emit_v4_indent(out, indent);
            emit_v4_simple_inline(out, statement);
            text_append(out, "\n");
            return;
        case STATEMENT_IF:
            emit_v4_if(out, statement, indent, false);
            return;
        case STATEMENT_WHILE:
            emit_v4_indent(out, indent);
            if (is_literal_true(statement->while_statement.condition)) {
                text_append(out, "for {\n");
            } else {
                text_append(out, "for ");
                emit_v4_expression(out, statement->while_statement.condition, 0);
                text_append(out, " {\n");
            }
            emit_v4_block_body(out, statement->while_statement.body, indent + 1);
            emit_v4_indent(out, indent);
            text_append(out, "}\n");
            return;
        case STATEMENT_DO:
            emit_v4_indent(out, indent);
            text_append(out, "for {\n");
            emit_v4_block_body(out, statement->while_statement.body, indent + 1);
            emit_v4_indent(out, indent + 1);
            text_append(out, "if !(");
            emit_v4_expression(out, statement->while_statement.condition, 0);
            text_append(out, ") {\n");
            emit_v4_indent(out, indent + 2);
            text_append(out, "break\n");
            emit_v4_indent(out, indent + 1);
            text_append(out, "}\n");
            emit_v4_indent(out, indent);
            text_append(out, "}\n");
            return;
        case STATEMENT_FOR:
            emit_v4_indent(out, indent);
            if (statement->for_statement.iterable != NULL) {
                text_append(out, "for ");
                text_append(out, statement->for_statement.index_name != NULL ? statement->for_statement.index_name : "_");
                text_append(out, ", ");
                text_append(out, statement->for_statement.element_name);
                text_append(out, " := range ");
                emit_v4_expression(out, statement->for_statement.iterable, 0);
                text_append(out, " {\n");
            } else if (statement->for_statement.initial == NULL && statement->for_statement.condition == NULL &&
                       statement->for_statement.step == NULL) {
                text_append(out, "for {\n");
            } else if (statement->for_statement.initial == NULL && statement->for_statement.step == NULL) {
                text_append(out, "for ");
                emit_v4_expression(out, statement->for_statement.condition, 0);
                text_append(out, " {\n");
            } else {
                text_append(out, "for ");
                emit_v4_simple_inline(out, statement->for_statement.initial);
                text_append(out, "; ");
                emit_v4_expression(out, statement->for_statement.condition, 0);
                text_append(out, "; ");
                emit_v4_simple_inline(out, statement->for_statement.step);
                text_append(out, " {\n");
            }
            emit_v4_block_body(out, statement->for_statement.body, indent + 1);
            emit_v4_indent(out, indent);
            text_append(out, "}\n");
            return;
        case STATEMENT_SWITCH:
            emit_v4_indent(out, indent);
            text_append(out, "switch ");
            emit_v4_expression(out, statement->switch_statement.value, 0);
            text_append(out, " {\n");
            for (int i = 0; i < statement->switch_statement.cases.count; i++) {
                const SwitchCase *entry = LIST_AT(statement->switch_statement.cases, SwitchCase, i);
                emit_v4_indent(out, indent);
                if (entry->is_default) {
                    text_append(out, "default:\n");
                } else {
                    text_append(out, "case ");
                    for (int j = 0; j < entry->values.count; j++) {
                        if (j > 0) {
                            text_append(out, ", ");
                        }
                        emit_v4_expression(out, LIST_AT(entry->values, Expression, j), 0);
                    }
                    text_append(out, ":\n");
                }
                emit_v4_block_body(out, entry->body, indent + 1);
            }
            emit_v4_indent(out, indent);
            text_append(out, "}\n");
            return;
        case STATEMENT_RETURN:
            emit_v4_indent(out, indent);
            text_append(out, "return");
            if (statement->return_value != NULL) {
                text_append(out, " ");
                emit_v4_expression(out, statement->return_value, 0);
            }
            text_append(out, "\n");
            return;
        case STATEMENT_BREAK:
            emit_v4_indent(out, indent);
            text_append(out, "break\n");
            return;
        case STATEMENT_CONTINUE:
            emit_v4_indent(out, indent);
            text_append(out, "continue\n");
            return;
        case STATEMENT_ASM:
            emit_v4_indent(out, indent);
            text_append(out, "asm {");
            text_append(out, statement->asm_text);
            text_append(out, "}\n");
            return;
        case STATEMENT_DEFER:
        case STATEMENT_MULTI_BIND:
        case STATEMENT_GO:
            return;
    }
}
