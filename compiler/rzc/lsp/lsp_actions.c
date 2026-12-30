#include "lsp/lsp.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/doc_data.h"

static bool is_imported(const LspDoc *doc, const char *pkg) {
    char q[128];
    snprintf(q, sizeof q, "\"%s\"", pkg);
    const char *p = doc->text;
    while ((p = strstr(p, "import")) != NULL) {
        if (p > doc->text && (isalnum((unsigned char)p[-1]) || p[-1] == '_')) { p += 6; continue; }
        const char *open = strchr(p, '(');
        const char *nl = strchr(p, '\n');
        if (open != NULL && (nl == NULL || open < nl)) {
            const char *close = strchr(open, ')');
            if (close != NULL) {
                const char *hit = strstr(open, q);
                if (hit != NULL && hit < close) { return true; }
            }
        } else {
            const char *hit = strstr(p, pkg);
            if (hit != NULL && (nl == NULL || hit < nl)) { return true; }
        }
        p += 6;
    }
    return false;
}

static void find_import_insert(const LspDoc *doc, int *ins_line, bool *has_block) {
    *ins_line = 0;
    *has_block = false;
    int line = 0;
    const char *p = doc->text;
    while (*p != '\0') {
        const char *start = p;
        while (*p != '\0' && *p != '\n') { p++; }
        if (strncmp(start, "import", 6) == 0 && (start[6] == ' ' || start[6] == '\t' || start[6] == '(')) {
            if (memchr(start, '(', (size_t)(p - start)) != NULL) {
                *has_block = true;
                const char *q = start;
                int bl = line;
                while (*q != '\0' && *q != ')') {
                    if (*q == '\n') { bl++; }
                    q++;
                }
                *ins_line = bl;
                return;
            }
        }
        if (*p == '\n') { p++; line++; }
    }
}

static void add_pkg_if_missing(const LspDoc *doc, const char *name, const char **pkgs, int *pkg_count) {
    if (*pkg_count >= 8 || is_imported(doc, name)) { return; }
    for (int k = 0; k < DOC_PACKAGE_COUNT; k++) {
        if (strcmp(DOC_PACKAGES[k].name, name) == 0) {
            pkgs[(*pkg_count)++] = DOC_PACKAGES[k].name;
            return;
        }
    }
}

void lsp_handle_code_action(const LspReq *req, const LspDoc *doc) {
    TextBuffer out = {0};
    text_append(&out, "[");
    int count = 0;
    if (doc != NULL) {
        const char *pkgs[8];
        int pkg_count = 0;
        const char *lt = NULL;
        size_t llen = 0;
        int target_line = req->range_start_line >= 0 ? req->range_start_line : req->line;
        if (lsp_line_text(doc, target_line, &lt, &llen)) {
            for (size_t i = 0; i < llen; i++) {
                if (lt[i] == '.' && i > 0 && (isalnum((unsigned char)lt[i - 1]) || lt[i - 1] == '_')) {
                    size_t s = i;
                    while (s > 0 && (isalnum((unsigned char)lt[s - 1]) || lt[s - 1] == '_')) { s--; }
                    char cand[64];
                    size_t n = i - s;
                    if (n > 0 && n < sizeof cand) {
                        memcpy(cand, lt + s, n);
                        cand[n] = '\0';
                        add_pkg_if_missing(doc, cand, pkgs, &pkg_count);
                    }
                }
            }
        }
        for (int i = 0; i < req->diag_count && pkg_count < 8; i++) {
            const char *m = req->diag_msgs[i];
            if (m == NULL) { continue; }
            for (int k = 0; k < DOC_PACKAGE_COUNT; k++) {
                char pat[96];
                snprintf(pat, sizeof pat, "'%s'", DOC_PACKAGES[k].name);
                if (strstr(m, pat) != NULL) { add_pkg_if_missing(doc, DOC_PACKAGES[k].name, pkgs, &pkg_count); }
            }
            for (int k = 0; k < DOC_SYMBOL_COUNT && pkg_count < 8; k++) {
                if (strchr(DOC_SYMBOLS[k].name, '.') != NULL) { continue; }
                char pat[128];
                snprintf(pat, sizeof pat, "'%s' is not declared", DOC_SYMBOLS[k].name);
                if (strstr(m, pat) != NULL) { add_pkg_if_missing(doc, DOC_SYMBOLS[k].pkg, pkgs, &pkg_count); break; }
            }
        }
        int ins_line = 0;
        bool has_block = false;
        find_import_insert(doc, &ins_line, &has_block);
        for (int i = 0; i < pkg_count; i++) {
            bool dup = false;
            for (int j = 0; j < i; j++) { if (strcmp(pkgs[i], pkgs[j]) == 0) { dup = true; } }
            if (dup) { continue; }
            if (count++ > 0) { text_append(&out, ","); }
            char title[96], ins[128];
            snprintf(title, sizeof title, "Import \"%s\"", pkgs[i]);
            if (has_block) { snprintf(ins, sizeof ins, "    \"%s\"\n", pkgs[i]); }
            else { snprintf(ins, sizeof ins, "import (\n    \"%s\"\n)\n\n", pkgs[i]); }
            text_append(&out, "{\"title\":");
            lsp_json_escape(&out, title);
            text_append(&out, ",\"kind\":\"quickfix\",\"edit\":{\"changes\":{");
            lsp_json_escape(&out, doc->uri);
            text_append(&out, ":[{\"range\":{\"start\":");
            lsp_append_pos(&out, ins_line, 0);
            text_append(&out, ",\"end\":");
            lsp_append_pos(&out, ins_line, 0);
            text_append(&out, "},\"newText\":");
            lsp_json_escape(&out, ins);
            text_append(&out, "}]}}}");
        }
    }
    text_append(&out, "]");
    lsp_write_result(req, out.data);
    free(out.data);
}

void lsp_handle_rename(const LspReq *req, const LspDoc *doc) {
    char word[128], owner[128];
    if (doc == NULL || req->new_name == NULL || req->new_name[0] == '\0' ||
        !lsp_word_at(doc, req->line, req->character, word, sizeof word, owner, sizeof owner, NULL, NULL)) {
        lsp_write_result(req, "null");
        return;
    }
    size_t wlen = strlen(word);
    TextBuffer out = {0};
    text_append(&out, "{\"changes\":{");
    lsp_json_escape(&out, doc->uri);
    text_append(&out, ":[");
    int count = 0, line = 0, col = 0;
    const char *p = doc->text;
    while (*p != '\0') {
        if (*p == '/' && p[1] == '/') {
            while (*p != '\0' && *p != '\n') { p++; col++; }
            continue;
        }
        if (*p == '/' && p[1] == '*') {
            p += 2; col += 2;
            while (*p != '\0' && !(*p == '*' && p[1] == '/')) {
                if (*p == '\n') { line++; col = 0; } else { col++; }
                p++;
            }
            if (*p != '\0') { p += 2; col += 2; }
            continue;
        }
        if (*p == '"' || *p == '\'' || *p == '`') {
            char q = *p++; col++;
            while (*p != '\0' && *p != q) {
                if (*p == '\\' && q != '`' && p[1] != '\0') { p += 2; col += 2; continue; }
                if (*p == '\n') { line++; col = 0; } else { col++; }
                p++;
            }
            if (*p == q) { p++; col++; }
            continue;
        }
        if (isalpha((unsigned char)*p) || *p == '_') {
            int scol = col;
            const char *s = p;
            while (isalnum((unsigned char)*p) || *p == '_') { p++; col++; }
            if ((size_t)(p - s) == wlen && memcmp(s, word, wlen) == 0) {
                if (count++ > 0) { text_append(&out, ","); }
                text_append(&out, "{\"range\":{\"start\":");
                lsp_append_pos(&out, line, scol);
                text_append(&out, ",\"end\":");
                lsp_append_pos(&out, line, col);
                text_append(&out, "},\"newText\":");
                lsp_json_escape(&out, req->new_name);
                text_append(&out, "}");
            }
            continue;
        }
        if (*p == '\n') { line++; col = 0; } else { col++; }
        p++;
    }
    text_append(&out, "]}}");
    lsp_write_result(req, out.data);
    free(out.data);
}
