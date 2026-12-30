#include "lsp/lsp.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/doc_data.h"

static void add_item(TextBuffer *out, int *count, const char *label, int kind, const char *detail, const char *doc) {
    if (*count > 0) { text_append(out, ","); }
    (*count)++;
    char kb[32];
    snprintf(kb, sizeof kb, ",\"kind\":%d", kind);
    text_append(out, "{\"label\":");
    lsp_json_escape(out, label);
    text_append(out, kb);
    if (detail != NULL && detail[0] != '\0') {
        text_append(out, ",\"detail\":");
        lsp_json_escape(out, detail);
    }
    if (doc != NULL && doc[0] != '\0') {
        text_append(out, ",\"documentation\":");
        lsp_json_escape(out, doc);
    }
    text_append(out, "}");
}

static void add_owner_items(TextBuffer *out, int *count, const LspDoc *doc, const char *owner, int line) {
    char pref[160], mpref[160];
    snprintf(pref, sizeof pref, "%s.", owner);
    size_t plen = strlen(pref);
    for (int i = 0; i < DOC_SYMBOL_COUNT; i++) {
        const DocSymbol *ds = &DOC_SYMBOLS[i];
        if (strncmp(ds->name, pref, plen) == 0) {
            add_item(out, count, ds->name + plen, 3, ds->sig, ds->desc);
        } else if (strcmp(ds->pkg, owner) == 0 && strchr(ds->name, '.') == NULL) {
            add_item(out, count, ds->name, 3, ds->sig, ds->desc);
        }
    }
    snprintf(mpref, sizeof mpref, "%s__", owner);
    size_t mlen = strlen(mpref);
    for (int i = 0; i < doc->sym_count; i++) {
        const LspSym *s = &doc->syms[i];
        if (strcmp(s->kind, "function") == 0 && strncmp(s->name, mpref, mlen) == 0) {
            add_item(out, count, s->name + mlen, 3, s->detail, NULL);
        }
    }
    const char *vt = lsp_infer_var_type(doc, owner, line);
    if (vt != NULL) {
        snprintf(pref, sizeof pref, "%s.", vt);
        plen = strlen(pref);
        for (int i = 0; i < DOC_SYMBOL_COUNT; i++) {
            if (strncmp(DOC_SYMBOLS[i].name, pref, plen) == 0) {
                add_item(out, count, DOC_SYMBOLS[i].name + plen, 2, DOC_SYMBOLS[i].sig, DOC_SYMBOLS[i].desc);
            }
        }
        snprintf(mpref, sizeof mpref, "%s__", vt);
        mlen = strlen(mpref);
        for (int i = 0; i < doc->sym_count; i++) {
            const LspSym *s = &doc->syms[i];
            if (strcmp(s->kind, "function") == 0 && strncmp(s->name, mpref, mlen) == 0) {
                add_item(out, count, s->name + mlen, 2, s->detail, NULL);
            } else if (strcmp(s->kind, "field") == 0 && strncmp(s->detail, vt, strlen(vt)) == 0) {
                add_item(out, count, s->name, 5, s->detail, NULL);
            }
        }
    }
}

void lsp_handle_completion(const LspReq *req, const LspDoc *doc) {
    static const char *const KEYWORDS[] = {
        "func", "var", "const", "type", "struct", "interface", "enum", "if", "else", "for", "switch",
        "match", "case", "default", "return", "break", "continue", "defer", "go", "scope", "select",
        "requires", "ensures", "import", "extern", "export", "range", "true", "false", "nil",
        "int", "float", "bool", "string", "error", "byte", "char", "i32", "i64", "u32", "u64",
    };
    TextBuffer out = {0};
    text_append(&out, "[");
    int count = 0;
    if (doc != NULL) {
        const char *ltext = NULL;
        size_t llen = 0;
        char owner[128] = {0};
        if (lsp_line_text(doc, req->line, &ltext, &llen)) {
            int p = req->character < (int)llen ? req->character : (int)llen;
            while (p > 0 && (isalnum((unsigned char)ltext[p - 1]) || ltext[p - 1] == '_')) { p--; }
            if (p > 0 && ltext[p - 1] == '.') {
                int oe = p - 1, os = oe;
                while (os > 0 && (isalnum((unsigned char)ltext[os - 1]) || ltext[os - 1] == '_')) { os--; }
                if (oe > os && (size_t)(oe - os) < sizeof owner) { memcpy(owner, ltext + os, (size_t)(oe - os)); }
            }
        }
        if (owner[0] != '\0') {
            add_owner_items(&out, &count, doc, owner, req->line);
            text_append(&out, "]");
            lsp_write_result(req, out.data);
            free(out.data);
            return;
        }
        for (int i = 0; i < doc->sym_count; i++) {
            const LspSym *s = &doc->syms[i];
            if (strcmp(s->kind, "function") == 0) { add_item(&out, &count, s->name, 3, s->detail, NULL); }
            else if (strcmp(s->kind, "struct") == 0) { add_item(&out, &count, s->name, 22, s->detail, NULL); }
            else if (strcmp(s->kind, "enum") == 0) { add_item(&out, &count, s->name, 13, s->detail, NULL); }
            else if (strcmp(s->kind, "builtin") == 0) { add_item(&out, &count, s->name, 3, s->detail, NULL); }
            else if (lsp_is_here(doc, s) && (s->scope_end <= 0 || (s->scope_start - 1 <= req->line && req->line <= s->scope_end - 1))) {
                add_item(&out, &count, s->name, 6, s->detail, NULL);
            }
        }
    }
    for (int i = 0; i < DOC_PACKAGE_COUNT; i++) {
        add_item(&out, &count, DOC_PACKAGES[i].name, 9, DOC_PACKAGES[i].summary, NULL);
    }
    for (size_t i = 0; i < sizeof KEYWORDS / sizeof KEYWORDS[0]; i++) {
        add_item(&out, &count, KEYWORDS[i], 14, "keyword", NULL);
    }
    text_append(&out, "]");
    lsp_write_result(req, out.data);
    free(out.data);
}
