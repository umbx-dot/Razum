#include "checking/checking.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/text_buffer.h"

static int find_member_idx(const EnumType *en, const char *name) {
    for (int i = 0; i < en->members.count; i++) {
        if (strcmp(LIST_AT(en->members, EnumMember, i)->name, name) == 0) { return i; }
    }
    return -1;
}

static bool enum_qualifier_matches(const EnumType *en, const char *qual) {
    if (qual == NULL || strcmp(en->name, qual) == 0) { return true; }
    return en->generic_base != NULL && strcmp(en->generic_base, qual) == 0;
}

static void check_exhaustiveness(const EnumType *en, const bool *covered, bool has_default, int line, int col) {
    if (has_default) {
        return;
    }
    TextBuffer missing = {0};
    int count = 0;
    for (int i = 0; i < en->members.count; i++) {
        if (!covered[i]) {
            if (count > 0) {
                text_append(&missing, ", ");
            }
            text_append(&missing, LIST_AT(en->members, EnumMember, i)->name);
            count++;
        }
    }
    if (count > 0) {
        const char *list = arena_copy_text(missing.data, missing.length);
        free(missing.data);
        compile_error(line, col, "match on '%s' is not exhaustive; missing variant(s): %s",
                      en->generic_base != NULL ? en->generic_base : en->name, list);
    }
    free(missing.data);
}

static void lower_plain_enum_match(Checker *checker, Statement *statement, const EnumType *en) {
    int n = en->members.count;
    bool *covered = arena_alloc((size_t)(n > 0 ? n : 1) * sizeof *covered);
    bool has_default = false;
    for (int i = 0; i < statement->switch_statement.cases.count; i++) {
        SwitchCase *sc = LIST_AT(statement->switch_statement.cases, SwitchCase, i);
        if (sc->is_default) {
            if (has_default) {
                compile_error(sc->line, sc->column, "match has more than one default arm");
            }
            has_default = true;
            continue;
        }
        if (!enum_qualifier_matches(en, sc->match_enum_name)) {
            compile_error(sc->line, sc->column, "match arm uses '%s', expected '%s'", sc->match_enum_name, en->name);
        }
        int idx = find_member_idx(en, sc->match_variant);
        if (idx < 0) {
            compile_error(sc->line, sc->column, "enum '%s' has no variant '%s'", en->name, sc->match_variant);
        }
        if (sc->match_bindings.count > 0) {
            compile_error(sc->line, sc->column, "plain enum variant '%s.%s' has no payload fields", en->name, sc->match_variant);
        }
        if (covered[idx]) {
            compile_error(sc->line, sc->column, "duplicate match arm for variant '%s.%s'", en->name, sc->match_variant);
        }
        covered[idx] = true;
        const EnumMember *m = LIST_AT(en->members, EnumMember, idx);
        Expression *cv = new_expression(EXPRESSION_INT, sc->line, sc->column);
        cv->int_literal.value = m->value;
        cv->int_literal.literal_type = TYPE_INT;
        cv->shape = en->shape;
        sc->values = (PointerList){0};
        arena_list_push(&sc->values, cv);
    }
    check_exhaustiveness(en, covered, has_default, statement->line, statement->column);
    statement->switch_statement.is_match = false;
    statement->switch_statement.is_exhaustive = true;
    int saved_break = checker->defer_break_base;
    checker->defer_break_base = checker->defer_stack.count;
    check_switch(checker, statement);
    checker->defer_break_base = saved_break;
}

void lower_match(Checker *checker, Statement *statement) {
    Expression *val = statement->switch_statement.value;
    check_expression(checker, val);
    if (val->shape != NULL && val->shape->enumeration != NULL) {
        lower_plain_enum_match(checker, statement, val->shape->enumeration);
        return;
    }
    if (!is_tagged_enum_shape(val->shape)) {
        compile_error(val->line, val->column, "match requires an enum or tagged union value, not %s",
                      val->shape != NULL ? describe_shape(val->shape) : type_with_article(val->type));
    }
    const EnumType *en = val->shape->structure->tagged_enum;
    int line = statement->line;
    int col = statement->column;
    char buf[32];
    int nlen = snprintf(buf, sizeof buf, "@mval_%d", checker->temp_counter++);
    const char *mname = arena_copy_text(buf, (size_t)nlen);
    Shape *eshape = clone_shape(val->shape);
    Statement *mdecl = new_statement(STATEMENT_DECLARATION, line, col);
    mdecl->declaration.name = mname;
    mdecl->declaration.shape = eshape;
    mdecl->declaration.type = TYPE_STRUCT;
    mdecl->declaration.initial = val;
    check_statement(checker, mdecl);
    if (mdecl->declaration.symbol != NULL) {
        mdecl->declaration.symbol->is_multi_return = true;
    }
    arena_list_push(checker->hoist_target, mdecl);

    int n = en->members.count;
    bool *covered = arena_alloc((size_t)(n > 0 ? n : 1) * sizeof *covered);
    bool has_default = false;
    for (int i = 0; i < statement->switch_statement.cases.count; i++) {
        SwitchCase *sc = LIST_AT(statement->switch_statement.cases, SwitchCase, i);
        if (sc->is_default) {
            if (has_default) {
                compile_error(sc->line, sc->column, "match has more than one default arm");
            }
            has_default = true;
            continue;
        }
        if (!enum_qualifier_matches(en, sc->match_enum_name)) {
            compile_error(sc->line, sc->column, "match arm uses '%s', expected '%s'",
                          sc->match_enum_name, en->generic_base != NULL ? en->generic_base : en->name);
        }
        int idx = find_member_idx(en, sc->match_variant);
        if (idx < 0) {
            compile_error(sc->line, sc->column, "enum '%s' has no variant '%s'",
                          en->generic_base != NULL ? en->generic_base : en->name, sc->match_variant);
        }
        const EnumMember *m = LIST_AT(en->members, EnumMember, idx);
        if (sc->match_bindings.count != m->payload_shapes.count) {
            compile_error(sc->line, sc->column, "variant '%s' has %d field(s), not %d",
                          m->name, m->payload_shapes.count, sc->match_bindings.count);
        }
        if (covered[idx]) {
            compile_error(sc->line, sc->column, "duplicate match arm for variant '%s'", m->name);
        }
        covered[idx] = true;
        Expression *cv = new_expression(EXPRESSION_INT, sc->line, sc->column);
        cv->int_literal.value = idx;
        cv->int_literal.literal_type = TYPE_INT;
        sc->values = (PointerList){0};
        arena_list_push(&sc->values, cv);
        if (sc->match_bindings.count > 0) {
            PointerList new_body = {0};
            for (int j = 0; j < sc->match_bindings.count; j++) {
                const char *bname = LIST_AT(sc->match_bindings, char, j);
                if (strcmp(bname, "_") == 0) {
                    continue;
                }
                char fbuf[32];
                snprintf(fbuf, sizeof fbuf, "_v%d_%d", idx, j);
                Expression *mref = new_expression(EXPRESSION_NAME, sc->line, sc->column);
                mref->name.name = mname;
                Expression *mfld = new_expression(EXPRESSION_FIELD, sc->line, sc->column);
                mfld->field.base = mref;
                mfld->field.name = arena_copy_text(fbuf, strlen(fbuf));
                Statement *bdecl = new_statement(STATEMENT_DECLARATION, sc->line, sc->column);
                bdecl->declaration.name = bname;
                bdecl->declaration.shape = clone_shape(LIST_AT(m->payload_shapes, Shape, j));
                bdecl->declaration.type = bdecl->declaration.shape->kind;
                bdecl->declaration.initial = mfld;
                arena_list_push(&new_body, bdecl);
            }
            for (int s = 0; s < sc->body->block.count; s++) {
                arena_list_push(&new_body, sc->body->block.items[s]);
            }
            sc->body->block = new_body;
        }
    }
    check_exhaustiveness(en, covered, has_default, line, col);
    Expression *mref = new_expression(EXPRESSION_NAME, line, col);
    mref->name.name = mname;
    Expression *tag_expr = new_expression(EXPRESSION_FIELD, line, col);
    tag_expr->field.base = mref;
    tag_expr->field.name = "@tag";
    statement->switch_statement.value = tag_expr;
    statement->switch_statement.is_match = false;
    statement->switch_statement.is_exhaustive = true;
    int saved_break = checker->defer_break_base;
    checker->defer_break_base = checker->defer_stack.count;
    check_switch(checker, statement);
    checker->defer_break_base = saved_break;
}
