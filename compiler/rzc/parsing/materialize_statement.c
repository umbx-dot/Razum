#include "parsing/native_parser.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "common/arena.h"

static SwitchCase *materialize_case(const ParseNode *nodes, int index) {
    const ParseNode *node = &nodes[index];
    SwitchCase *branch = arena_alloc(sizeof *branch);
    branch->line = node->line;
    branch->column = node->column;
    branch->is_default = node->flags != 0;
    for (int value = node->first; value != 0; value = nodes[value].next) {
        arena_list_push(&branch->values, materialize_expression(nodes, value));
    }
    branch->body = materialize_statement(nodes, node->second);
    return branch;
}

static void materialize_for(Statement *statement, const ParseNode *nodes, const ParseNode *node) {
    statement->for_statement.body = materialize_statement(nodes, node->fourth);
    if (node->token != NULL) {
        const Token *element = (const Token *)node->token;
        const Token *index = (const Token *)node->alternate;
        statement->for_statement.element_name = element->text;
        if (index != NULL) {
            statement->for_statement.index_name = index->text;
        }
        statement->for_statement.iterable = materialize_expression(nodes, node->first);
    } else {
        statement->for_statement.initial = materialize_statement(nodes, node->first);
        statement->for_statement.condition = materialize_expression(nodes, node->second);
        statement->for_statement.step = materialize_statement(nodes, node->third);
    }
}

Statement *materialize_statement(const ParseNode *nodes, int index) {
    if (index == 0) {
        return NULL;
    }
    const ParseNode *node = &nodes[index];
    const Token *token = (const Token *)node->token;
    Statement *statement = new_statement((StatementKind)(node->kind - PARSE_STATEMENT_BASE), node->line, node->column);
    switch (statement->kind) {
        case STATEMENT_BLOCK:
            statement->is_unsafe = node->flags != 0;
            for (int child = node->first; child != 0; child = nodes[child].next) {
                arena_list_push(&statement->block, materialize_statement(nodes, child));
            }
            break;
        case STATEMENT_DECLARATION: {
            enum { DECL_CONST = 1, DECL_INFERRED = 2, DECL_READONLY = 4 };
            statement->declaration.name = token->text;
            statement->declaration.initial = materialize_expression(nodes, node->second);
            statement->declaration.is_const = (node->flags & DECL_CONST) != 0;
            statement->declaration.inferred = (node->flags & DECL_INFERRED) != 0;
            statement->declaration.is_readonly = (node->flags & DECL_READONLY) != 0;
            if (node->first != 0) {
                Shape *shape = materialize_shape(nodes, node->first);
                statement->declaration.shape = shape;
                statement->declaration.type = shape->kind;
            }
            break;
        }
        case STATEMENT_ASSIGNMENT:
            statement->assignment.operator = (Operator)node->detail;
            statement->assignment.target = materialize_expression(nodes, node->first);
            statement->assignment.value = materialize_expression(nodes, node->second);
            break;
        case STATEMENT_INCREMENT:
            statement->increment.target = materialize_expression(nodes, node->first);
            statement->increment.is_increment = node->flags != 0;
            break;
        case STATEMENT_IF:
            statement->if_statement.condition = materialize_expression(nodes, node->first);
            statement->if_statement.then_branch = materialize_statement(nodes, node->second);
            statement->if_statement.else_branch = materialize_statement(nodes, node->third);
            break;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            statement->while_statement.condition = materialize_expression(nodes, node->first);
            statement->while_statement.body = materialize_statement(nodes, node->second);
            break;
        case STATEMENT_FOR:
            materialize_for(statement, nodes, node);
            break;
        case STATEMENT_RETURN:
            statement->return_value = materialize_expression(nodes, node->first);
            break;
        case STATEMENT_CALL:
            statement->call = materialize_expression(nodes, node->first);
            break;
        case STATEMENT_ASM:
            statement->asm_text = token->text;
            break;
        case STATEMENT_SWITCH:
            statement->switch_statement.value = materialize_expression(nodes, node->first);
            for (int branch = node->second; branch != 0; branch = nodes[branch].next) {
                arena_list_push(&statement->switch_statement.cases, materialize_case(nodes, branch));
            }
            break;
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE:
            break;
    }
    return statement;
}
#endif
