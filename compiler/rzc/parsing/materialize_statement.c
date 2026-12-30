#include "parsing/native_parser.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "common/arena.h"

static SwitchCase *materialize_case(const ParseNode *nodes, int index) {
    const ParseNode *node = &nodes[index];
    SwitchCase *branch = arena_alloc(sizeof *branch);
    branch->line = node->line;
    branch->column = node->column;
    branch->is_default = (node->flags & 1) != 0;
    branch->is_select_recv = (node->flags & 2) != 0;
    branch->is_select_send = (node->flags & 4) != 0;
    if ((node->flags & 8) != 0) {
        if (node->token != NULL) {
            branch->match_variant = ((const Token *)node->token)->text;
        }
        if (node->alternate != NULL) {
            branch->match_enum_name = ((const Token *)node->alternate)->text;
        }
        for (int b = node->first; b != 0; b = nodes[b].next) {
            const Token *bt = (const Token *)nodes[b].token;
            arena_list_push(&branch->match_bindings, (void *)bt->text);
        }
    } else {
        if (node->token != NULL) {
            branch->select_var = ((const Token *)node->token)->text;
        }
        if (node->alternate != NULL) {
            branch->select_ok = ((const Token *)node->alternate)->text;
        }
        for (int value = node->first; value != 0; value = nodes[value].next) {
            arena_list_push(&branch->values, materialize_expression(nodes, value));
        }
    }
    branch->body = materialize_statement(nodes, node->second);
    return branch;
}

static void materialize_for(Statement *statement, const ParseNode *nodes, const ParseNode *node) {
    statement->for_statement.body = materialize_statement(nodes, node->fourth);
    if (node->token != NULL) {
        const Token *element = (const Token *)node->token;
        const Token *index = (const Token *)node->alternate;
        statement->for_statement.element_name = node->flags != 0 ? "_" : element->text;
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
    StatementKind kind = node->kind == 47 ? STATEMENT_DEFER :
                         node->kind == 57 ? STATEMENT_MULTI_BIND :
                         node->kind == 58 ? STATEMENT_GO :
                         (StatementKind)(node->kind - PARSE_STATEMENT_BASE);
    Statement *statement = new_statement(kind, node->line, node->column);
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
            for (int extra = node->second; extra != 0; extra = nodes[extra].next) {
                arena_list_push(&statement->extra_return_values, materialize_expression(nodes, extra));
            }
            break;
        case STATEMENT_CALL:
            statement->call = materialize_expression(nodes, node->first);
            break;
        case STATEMENT_ASM:
            statement->asm_text = token->text;
            break;
        case STATEMENT_SWITCH:
            statement->switch_statement.is_select = (node->flags & 1) != 0;
            statement->switch_statement.is_match = (node->flags & 2) != 0;
            statement->switch_statement.value = materialize_expression(nodes, node->first);
            for (int branch = node->second; branch != 0; branch = nodes[branch].next) {
                arena_list_push(&statement->switch_statement.cases, materialize_case(nodes, branch));
            }
            break;
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE:
            break;
        case STATEMENT_DEFER:
            statement->defer_body = materialize_statement(nodes, node->first);
            break;
        case STATEMENT_MULTI_BIND:
            statement->multi_bind.is_declare = node->flags != 0;
            for (int target = node->first; target != 0; target = nodes[target].next) {
                const Token *name = (const Token *)nodes[target].token;
                arena_list_push(&statement->multi_bind.targets, (void *)name->text);
            }
            statement->multi_bind.call = materialize_expression(nodes, node->second);
            break;
        case STATEMENT_GO:
            if ((node->flags & 4) != 0) {
                statement->go_statement.is_scope = true;
                statement->go_statement.body = materialize_statement(nodes, node->second);
                break;
            }
            statement->go_statement.os_thread = (node->flags & 2) != 0;
            if ((node->flags & 1) == 0) {
                statement->go_statement.call = materialize_expression(nodes, node->first);
            } else {
                for (int id = node->first; id != 0; id = nodes[id].next) {
                    const ParseNode *child = &nodes[id];
                    const Token *name = (const Token *)child->token;
                    Parameter *param = arena_alloc(sizeof *param);
                    param->name = name->text;
                    param->shape = materialize_shape(nodes, child->first);
                    param->type = param->shape->kind;
                    param->line = child->line;
                    param->column = child->column;
                    arena_list_push(&statement->go_statement.parameters, param);
                }
                statement->go_statement.body = materialize_statement(nodes, node->second);
                for (int id = node->third; id != 0; id = nodes[id].next) {
                    arena_list_push(&statement->go_statement.arguments, materialize_expression(nodes, id));
                }
            }
            break;
    }
    return statement;
}
#endif
