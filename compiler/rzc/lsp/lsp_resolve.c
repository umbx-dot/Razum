#include "lsp/lsp.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "driver/doc_data.h"

bool lsp_is_here(const LspDoc *doc, const LspSym *sym) {
    return strncmp(sym->file, "<rzc>/", 6) != 0 && strcmp(sym->file, "<built in>") != 0 &&
           lsp_same_path(sym->file, doc->path);
}

static bool extract_cap_type(const char *detail, char *out, size_t cap) {
    for (const char *p = detail; *p != '\0'; p++) {
        if (*p >= 'A' && *p <= 'Z' && (p == detail || !isalnum((unsigned char)p[-1]))) {
            size_t n = 0;
            while (isalnum((unsigned char)p[n]) || p[n] == '_') { n++; }
            if (n >= cap) { n = cap - 1; }
            memcpy(out, p, n);
            out[n] = '\0';
            return true;
        }
    }
    return false;
}

const char *lsp_infer_var_type(const LspDoc *doc, const char *name, int line) {
    static char type_buf[128];
    const LspSym *best = NULL;
    for (int i = 0; i < doc->sym_count; i++) {
        const LspSym *s = &doc->syms[i];
        if (strcmp(s->name, name) != 0 || s->line - 1 > line) { continue; }
        if (s->scope_end > 0 && (line < s->scope_start - 1 || line > s->scope_end - 1)) { continue; }
        if (best == NULL || s->line >= best->line) { best = s; }
    }
    if (best != NULL && extract_cap_type(best->detail, type_buf, sizeof type_buf)) {
        return type_buf;
    }
    return NULL;
}

const LspSym *lsp_resolve_sym(const LspDoc *doc, const char *word, const char *owner, int line, char *display, size_t dcap) {
    if (owner[0] != '\0') {
        char mangled[256];
        snprintf(mangled, sizeof mangled, "%s__%s", owner, word);
        for (int i = 0; i < doc->sym_count; i++) {
            const LspSym *s = &doc->syms[i];
            if (strcmp(s->kind, "function") == 0 && strcmp(s->name, mangled) == 0) {
                snprintf(display, dcap, "%s.%s", owner, word);
                return s;
            }
        }
        const char *vt = lsp_infer_var_type(doc, owner, line);
        if (vt != NULL) {
            snprintf(mangled, sizeof mangled, "%s__%s", vt, word);
            for (int i = 0; i < doc->sym_count; i++) {
                const LspSym *s = &doc->syms[i];
                if (strcmp(s->kind, "function") == 0 && strcmp(s->name, mangled) == 0) {
                    snprintf(display, dcap, "%s.%s", vt, word);
                    return s;
                }
            }
        }
        char pref[160];
        snprintf(pref, sizeof pref, "%s.", owner);
        for (int i = 0; i < doc->sym_count; i++) {
            const LspSym *s = &doc->syms[i];
            if (strcmp(s->kind, "member") == 0 && strcmp(s->name, word) == 0 &&
                strncmp(s->detail, pref, strlen(pref)) == 0) {
                snprintf(display, dcap, "%s.%s", owner, word);
                return s;
            }
        }
        for (int i = 0; i < doc->sym_count; i++) {
            const LspSym *s = &doc->syms[i];
            if (strcmp(s->kind, "field") == 0 && strcmp(s->name, word) == 0) {
                snprintf(display, dcap, "%s", word);
                return s;
            }
        }
        return NULL;
    }
    const LspSym *best_local = NULL;
    for (int i = 0; i < doc->sym_count; i++) {
        const LspSym *s = &doc->syms[i];
        if (strcmp(s->name, word) == 0 && s->scope_end > 0 && lsp_is_here(doc, s) &&
            s->scope_start - 1 <= line && line <= s->scope_end - 1 && s->line - 1 <= line) {
            if (best_local == NULL || s->line > best_local->line || (s->line == best_local->line && s->col > best_local->col)) {
                best_local = s;
            }
        }
    }
    if (best_local != NULL) { snprintf(display, dcap, "%s", word); return best_local; }
    const LspSym *best_global = NULL;
    for (int i = 0; i < doc->sym_count; i++) {
        const LspSym *s = &doc->syms[i];
        if (strcmp(s->name, word) == 0 && s->scope_end <= 0 &&
            strcmp(s->kind, "member") != 0 && strcmp(s->kind, "field") != 0) {
            if (best_global == NULL || (lsp_is_here(doc, s) && !lsp_is_here(doc, best_global))) {
                best_global = s;
            }
        }
    }
    if (best_global != NULL) { snprintf(display, dcap, "%s", word); }
    return best_global;
}

int lsp_find_doc_sym_idx(const char *key) {
    for (int i = 0; i < DOC_SYMBOL_COUNT; i++) {
        if (strcmp(DOC_SYMBOLS[i].name, key) == 0) { return i; }
    }
    return -1;
}
