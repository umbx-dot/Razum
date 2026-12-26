#include "migrate/v3/v3_parse.h"

#include <string.h>

#include "common/diagnostics.h"

Statement *v3_parse_statement(TokenStream *stream) {
    const Token *token = stream_current(stream);
    if (token->kind == TOKEN_NAME && strcmp(token->text, "unsafe") == 0 && stream_is_operator(stream, "{", 1)) {
        stream_advance(stream);
        Statement *block = v3_parse_block(stream);
        block->is_unsafe = true;
        return block;
    }
    if (token->kind == TOKEN_ASM) {
        stream_advance(stream);
        Statement *statement = new_statement(STATEMENT_ASM, token->line, token->column);
        statement->asm_text = token->text;
        return statement;
    }
    if (stream_is_operator(stream, "{", 0)) {
        return v3_parse_block(stream);
    }
    if (stream_accept_keyword(stream, "const")) {
        Statement *declaration = v3_parse_declaration(stream, true);
        if (declaration->declaration.inferred) {
            compile_error(token->line, token->column, "use localconst for an inferred immutable declaration");
        }
        if (declaration->declaration.initial == NULL) {
            compile_error(token->line, token->column, "const '%s' needs a value, as in const int %s = 10;",
                          declaration->declaration.name, declaration->declaration.name);
        }
        declaration->declaration.is_const = true;
        return declaration;
    }
    if (v3_starts_declaration(stream)) {
        return v3_parse_declaration(stream, true);
    }
    Statement *control = v3_parse_control_statement(stream);
    if (control != NULL) {
        return control;
    }
    Statement *statement = v3_parse_simple_statement(stream);
    stream_end_statement(stream);
    return statement;
}
