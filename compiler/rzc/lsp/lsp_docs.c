#include "lsp/lsp.h"

#include <stdlib.h>
#include <string.h>

void lsp_doc_free_analysis(LspDoc *doc) {
    for (int i = 0; i < doc->diag_count; i++) {
        free(doc->diags[i].path);
        free(doc->diags[i].msg);
    }
    free(doc->diags);
    doc->diags = NULL;
    doc->diag_count = 0;
    for (int i = 0; i < doc->sym_count; i++) {
        free(doc->syms[i].kind);
        free(doc->syms[i].name);
        free(doc->syms[i].detail);
        free(doc->syms[i].file);
    }
    free(doc->syms);
    doc->syms = NULL;
    doc->sym_count = 0;
    doc->analyzed = false;
}

LspDoc *lsp_doc_find(LspState *state, const char *uri) {
    if (uri == NULL) { return NULL; }
    for (int i = 0; i < state->doc_count; i++) {
        if (strcmp(state->docs[i].uri, uri) == 0) { return &state->docs[i]; }
    }
    return NULL;
}

LspDoc *lsp_doc_open(LspState *state, const char *uri, const char *text, int version) {
    LspDoc *existing = lsp_doc_find(state, uri);
    if (existing != NULL) { return lsp_doc_update(state, uri, text, version); }
    if (state->doc_count == state->doc_cap) {
        int next = state->doc_cap == 0 ? 16 : state->doc_cap * 2;
        LspDoc *grown = realloc(state->docs, (size_t)next * sizeof *grown);
        if (grown == NULL) { return NULL; }
        state->docs = grown;
        state->doc_cap = next;
    }
    LspDoc *doc = &state->docs[state->doc_count++];
    memset(doc, 0, sizeof *doc);
    doc->uri = lsp_strdup(uri);
    doc->path = lsp_uri_to_path(uri);
    doc->text = lsp_strdup(text != NULL ? text : "");
    doc->length = strlen(doc->text);
    doc->version = version;
    return doc;
}

LspDoc *lsp_doc_update(LspState *state, const char *uri, const char *text, int version) {
    LspDoc *doc = lsp_doc_find(state, uri);
    if (doc == NULL) { return lsp_doc_open(state, uri, text, version); }
    if (text != NULL) {
        free(doc->text);
        doc->text = lsp_strdup(text);
        doc->length = strlen(doc->text);
    }
    doc->version = version;
    doc->analyzed = false;
    return doc;
}

void lsp_doc_close(LspState *state, const char *uri) {
    for (int i = 0; i < state->doc_count; i++) {
        if (strcmp(state->docs[i].uri, uri) == 0) {
            lsp_doc_free_analysis(&state->docs[i]);
            free(state->docs[i].uri);
            free(state->docs[i].path);
            free(state->docs[i].text);
            state->docs[i] = state->docs[--state->doc_count];
            return;
        }
    }
}

void lsp_state_free(LspState *state) {
    for (int i = 0; i < state->doc_count; i++) {
        lsp_doc_free_analysis(&state->docs[i]);
        free(state->docs[i].uri);
        free(state->docs[i].path);
        free(state->docs[i].text);
    }
    free(state->docs);
    free(state->root_path);
    memset(state, 0, sizeof *state);
}
