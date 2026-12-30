#include "lsp/lsp.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "format/format.h"

void lsp_handle_formatting(const LspReq *req, const LspDoc *doc) {
    if (doc == NULL) {
        lsp_write_result(req, "[]");
        return;
    }
    char *formatted = format_razum_source(doc->text, doc->length);
    if (formatted == NULL || strcmp(formatted, doc->text) == 0) {
        free(formatted);
        lsp_write_result(req, "[]");
        return;
    }
    int last_line = 0, last_col = 0;
    for (const char *p = doc->text; *p != '\0'; p++) {
        if (*p == '\n') { last_line++; last_col = 0; }
        else { last_col++; }
    }
    TextBuffer out = {0};
    text_append(&out, "[{\"range\":{\"start\":{\"line\":0,\"character\":0},\"end\":");
    lsp_append_pos(&out, last_line, last_col);
    text_append(&out, "},\"newText\":");
    lsp_json_escape(&out, formatted);
    text_append(&out, "}]");
    lsp_write_result(req, out.data);
    free(out.data);
    free(formatted);
}

static bool is_trivial_rhs(const char *rhs) {
    while (*rhs == ' ' || *rhs == '\t') { rhs++; }
    if (*rhs == '"' || *rhs == '\'' || *rhs == '`') { return true; }
    if (strncmp(rhs, "true", 4) == 0 || strncmp(rhs, "false", 5) == 0 || strncmp(rhs, "nil", 3) == 0) {
        return true;
    }
    if (*rhs == '-' || isdigit((unsigned char)*rhs)) {
        const char *p = rhs + 1;
        while (isdigit((unsigned char)*p) || *p == '.') { p++; }
        while (*p == ' ' || *p == '\t') { p++; }
        if (*p == '\0' || *p == ';' || *p == '\r' || *p == '\n') { return true; }
    }
    return false;
}

static void clean_type_from_detail(const char *detail, const char *name, char *out, size_t cap) {
    out[0] = '\0';
    size_t nlen = strlen(name), dlen = strlen(detail);
    if (dlen > nlen + 1 && strcmp(detail + dlen - nlen, name) == 0 && detail[dlen - nlen - 1] == ' ') {
        size_t tlen = dlen - nlen - 1;
        if (strncmp(detail, "localconst ", 11) == 0) { detail += 11; tlen -= 11; }
        else if (strncmp(detail, "const ", 6) == 0) { detail += 6; tlen -= 6; }
        if (tlen >= cap) { tlen = cap - 1; }
        memcpy(out, detail, tlen);
        out[tlen] = '\0';
    }
}

void lsp_handle_inlay_hint(const LspReq *req, const LspDoc *doc) {
    TextBuffer out = {0};
    text_append(&out, "[");
    int count = 0;
    if (doc != NULL) {
        int start = req->range_start_line < 0 ? 0 : req->range_start_line;
        int end = req->range_end_line > 0 ? req->range_end_line : 100000;
        for (int ln = start; ln <= end; ln++) {
            const char *lt = NULL;
            size_t llen = 0;
            if (!lsp_line_text(doc, ln, &lt, &llen)) { break; }
            const char *assign = NULL;
            for (size_t i = 0; i + 1 < llen; i++) {
                if (lt[i] == ':' && lt[i + 1] == '=') { assign = lt + i; break; }
            }
            if (assign == NULL || is_trivial_rhs(assign + 2)) { continue; }
            const char *p = lt;
            while (p < assign) {
                while (p < assign && !isalpha((unsigned char)*p) && *p != '_') { p++; }
                const char *id = p;
                while (p < assign && (isalnum((unsigned char)*p) || *p == '_')) { p++; }
                size_t idlen = (size_t)(p - id);
                if (idlen == 0 || (idlen == 1 && *id == '_') || idlen >= 128) { continue; }
                if ((idlen == 2 && strncmp(id, "if", 2) == 0) || (idlen == 3 && strncmp(id, "for", 3) == 0)) { continue; }
                char name[128];
                memcpy(name, id, idlen);
                name[idlen] = '\0';
                for (int i = 0; i < doc->sym_count; i++) {
                    const LspSym *s = &doc->syms[i];
                    if (s->line - 1 == ln && strcmp(s->name, name) == 0 &&
                        (strcmp(s->kind, "local") == 0 || strcmp(s->kind, "variable") == 0)) {
                        char tbuf[128];
                        clean_type_from_detail(s->detail, name, tbuf, sizeof tbuf);
                        if (tbuf[0] != '\0') {
                            if (count++ > 0) { text_append(&out, ","); }
                            char lbl[140];
                            snprintf(lbl, sizeof lbl, ": %s", tbuf);
                            text_append(&out, "{\"position\":");
                            lsp_append_pos(&out, ln, (int)(p - lt));
                            text_append(&out, ",\"label\":");
                            lsp_json_escape(&out, lbl);
                            text_append(&out, ",\"kind\":1,\"paddingLeft\":false}");
                        }
                        break;
                    }
                }
            }
        }
    }
    text_append(&out, "]");
    lsp_write_result(req, out.data);
    free(out.data);
}
