#include "lsp/lsp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/doc_data.h"

void lsp_publish_diagnostics(const LspDoc *doc) {
    TextBuffer out = {0};
    text_append(&out, "{\"uri\":");
    lsp_json_escape(&out, doc->uri);
    text_append(&out, ",\"diagnostics\":[");
    int emitted = 0;
    for (int i = 0; i < doc->diag_count; i++) {
        const LspDiag *d = &doc->diags[i];
        if (!lsp_same_path(d->path, doc->path) && emitted > 0) { continue; }
        if (emitted++ > 0) { text_append(&out, ","); }
        text_append(&out, "{\"range\":{\"start\":");
        lsp_append_pos(&out, d->line, d->col);
        text_append(&out, ",\"end\":");
        lsp_append_pos(&out, d->line, d->col + 1);
        char sev[32];
        snprintf(sev, sizeof sev, "},\"severity\":%d", d->severity);
        text_append(&out, sev);
        text_append(&out, ",\"source\":\"rzc\",\"message\":");
        lsp_json_escape(&out, d->msg);
        text_append(&out, "}");
    }
    text_append(&out, "]}");
    lsp_write_notify("textDocument/publishDiagnostics", out.data);
    free(out.data);
}

void lsp_handle_hover(const LspReq *req, const LspDoc *doc) {
    char word[128], owner[128], display[256];
    if (doc == NULL || !lsp_word_at(doc, req->line, req->character, word, sizeof word, owner, sizeof owner, NULL, NULL)) {
        lsp_write_result(req, "null");
        return;
    }
    const LspSym *sym = lsp_resolve_sym(doc, word, owner, req->line, display, sizeof display);
    int dsi = -1;
    if (owner[0] != '\0') {
        char key[256];
        snprintf(key, sizeof key, "%s.%s", owner, word);
        dsi = lsp_find_doc_sym_idx(key);
        if (dsi < 0) {
            const char *vt = lsp_infer_var_type(doc, owner, req->line);
            if (vt != NULL) {
                snprintf(key, sizeof key, "%s.%s", vt, word);
                dsi = lsp_find_doc_sym_idx(key);
            }
        }
    } else {
        dsi = lsp_find_doc_sym_idx(word);
    }
    if (sym == NULL && dsi < 0) {
        lsp_write_result(req, "null");
        return;
    }
    const DocSymbol *ds = dsi >= 0 ? &DOC_SYMBOLS[dsi] : NULL;
    TextBuffer md = {0};
    text_append(&md, "```razum\n");
    text_append(&md, ds != NULL ? ds->sig : sym->detail);
    text_append(&md, "\n```\n");
    if (ds != NULL && ds->desc[0] != '\0') {
        text_append(&md, "\n");
        text_append(&md, ds->desc);
        text_append(&md, "\n");
    }
    if (ds != NULL && ds->example[0] != '\0') {
        text_append(&md, "\n**Example:**\n```razum\n");
        text_append(&md, ds->example);
        text_append(&md, "\n```\n");
    }
    if (sym != NULL && strcmp(sym->kind, "builtin") != 0) {
        char orig[256];
        snprintf(orig, sizeof orig, "\n*%s* · line %d", sym->kind, sym->line);
        text_append(&md, orig);
    } else if (ds != NULL) {
        char orig[256];
        snprintf(orig, sizeof orig, "\n*stdlib package `%s`*", ds->pkg);
        text_append(&md, orig);
    }
    TextBuffer res = {0};
    text_append(&res, "{\"contents\":{\"kind\":\"markdown\",\"value\":");
    lsp_json_escape(&res, md.data);
    text_append(&res, "}}");
    lsp_write_result(req, res.data);
    free(md.data);
    free(res.data);
}

void lsp_handle_definition(const LspReq *req, const LspDoc *doc) {
    char word[128], owner[128], display[256];
    if (doc == NULL || !lsp_word_at(doc, req->line, req->character, word, sizeof word, owner, sizeof owner, NULL, NULL)) {
        lsp_write_result(req, "null");
        return;
    }
    const LspSym *sym = lsp_resolve_sym(doc, word, owner, req->line, display, sizeof display);
    if (sym == NULL || strcmp(sym->kind, "builtin") == 0) {
        lsp_write_result(req, "null");
        return;
    }
    char *uri = lsp_path_to_uri(sym->file);
    int ln = sym->line > 0 ? sym->line - 1 : 0;
    int cl = sym->col > 0 ? sym->col - 1 : 0;
    TextBuffer res = {0};
    text_append(&res, "{\"uri\":");
    lsp_json_escape(&res, uri);
    text_append(&res, ",\"range\":{\"start\":");
    lsp_append_pos(&res, ln, cl);
    text_append(&res, ",\"end\":");
    lsp_append_pos(&res, ln, cl + (int)strlen(sym->name));
    text_append(&res, "}}");
    lsp_write_result(req, res.data);
    free(uri);
    free(res.data);
}

static int sym_kind_code(const char *kind) {
    if (strcmp(kind, "function") == 0) { return 12; }
    if (strcmp(kind, "struct") == 0) { return 23; }
    if (strcmp(kind, "enum") == 0) { return 10; }
    if (strcmp(kind, "const") == 0) { return 14; }
    if (strcmp(kind, "global") == 0) { return 13; }
    if (strcmp(kind, "field") == 0) { return 8; }
    if (strcmp(kind, "member") == 0) { return 22; }
    return 13;
}

void lsp_handle_document_symbol(const LspReq *req, const LspDoc *doc) {
    TextBuffer out = {0};
    text_append(&out, "[");
    int count = 0;
    if (doc != NULL) {
        for (int i = 0; i < doc->sym_count; i++) {
            const LspSym *s = &doc->syms[i];
            if (!lsp_is_here(doc, s) || s->scope_end > 0) { continue; }
            if (count++ > 0) { text_append(&out, ","); }
            int ln = s->line > 0 ? s->line - 1 : 0;
            int cl = s->col > 0 ? s->col - 1 : 0;
            char kb[32];
            snprintf(kb, sizeof kb, ",\"kind\":%d", sym_kind_code(s->kind));
            text_append(&out, "{\"name\":");
            lsp_json_escape(&out, s->name);
            text_append(&out, ",\"detail\":");
            lsp_json_escape(&out, s->detail);
            text_append(&out, kb);
            text_append(&out, ",\"range\":{\"start\":");
            lsp_append_pos(&out, ln, cl);
            text_append(&out, ",\"end\":");
            lsp_append_pos(&out, ln, cl + (int)strlen(s->name));
            text_append(&out, "},\"selectionRange\":{\"start\":");
            lsp_append_pos(&out, ln, cl);
            text_append(&out, ",\"end\":");
            lsp_append_pos(&out, ln, cl + (int)strlen(s->name));
            text_append(&out, "}}");
        }
    }
    text_append(&out, "]");
    lsp_write_result(req, out.data);
    free(out.data);
}
