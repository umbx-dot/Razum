#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "common/text_buffer.h"

struct DocSymbol;

typedef struct {
    int line;
    int col;
    int severity;
    char *path;
    char *msg;
} LspDiag;

typedef struct {
    char *kind;
    char *name;
    char *detail;
    char *file;
    int line;
    int col;
    int scope_start;
    int scope_end;
} LspSym;

typedef struct {
    char *uri;
    char *path;
    char *text;
    size_t length;
    int version;
    LspDiag *diags;
    int diag_count;
    LspSym *syms;
    int sym_count;
    bool analyzed;
} LspDoc;

typedef struct {
    LspDoc *docs;
    int doc_count;
    int doc_cap;
    char *root_path;
    bool shutdown;
    bool running;
} LspState;

typedef struct {
    bool has_id;
    bool id_is_str;
    long id_num;
    char id_str[64];
    char method[96];
    char *uri;
    char *root_uri;
    char *text;
    int line;
    int character;
    char *new_name;
    int range_start_line;
    int range_end_line;
    int version;
    char *diag_msgs[16];
    int diag_count;
} LspReq;

int rzc_run_lsp(void);

char *lsp_strdup(const char *s);
char *lsp_strndup(const char *s, size_t n);
char *lsp_json_parse_string(const char *p, const char **end_out);
const char *lsp_json_obj_get(const char *obj, const char *key);
const char *lsp_json_arr_get(const char *arr, int index);
bool lsp_json_get_int(const char *val, int *out);
void lsp_json_escape(TextBuffer *out, const char *s);
void lsp_append_pos(TextBuffer *out, int line, int col);

char *lsp_read_message(void);
void lsp_write_json(const char *body);
void lsp_write_result(const LspReq *req, const char *result_json);
void lsp_write_notify(const char *method, const char *params_json);
void lsp_write_error(const LspReq *req, int code, const char *msg);
bool lsp_parse_request(const char *json, LspReq *req);
void lsp_req_free(LspReq *req);

char *lsp_uri_to_path(const char *uri);
char *lsp_path_to_uri(const char *path);
bool lsp_same_path(const char *a, const char *b);
bool lsp_line_text(const LspDoc *doc, int line, const char **start, size_t *len);
bool lsp_word_at(const LspDoc *doc, int line, int ch, char *word, size_t wcap, char *owner, size_t ocap, int *out_start, int *out_end);

LspDoc *lsp_doc_find(LspState *state, const char *uri);
LspDoc *lsp_doc_open(LspState *state, const char *uri, const char *text, int version);
LspDoc *lsp_doc_update(LspState *state, const char *uri, const char *text, int version);
void lsp_doc_close(LspState *state, const char *uri);
void lsp_doc_free_analysis(LspDoc *doc);
void lsp_state_free(LspState *state);

void lsp_analyze_doc(LspState *state, LspDoc *doc);
bool lsp_is_here(const LspDoc *doc, const LspSym *sym);
const char *lsp_infer_var_type(const LspDoc *doc, const char *name, int line);
const LspSym *lsp_resolve_sym(const LspDoc *doc, const char *word, const char *owner, int line, char *display, size_t dcap);
int lsp_find_doc_sym_idx(const char *key);

void lsp_publish_diagnostics(const LspDoc *doc);
void lsp_handle_hover(const LspReq *req, const LspDoc *doc);
void lsp_handle_definition(const LspReq *req, const LspDoc *doc);
void lsp_handle_completion(const LspReq *req, const LspDoc *doc);
void lsp_handle_document_symbol(const LspReq *req, const LspDoc *doc);
void lsp_handle_formatting(const LspReq *req, const LspDoc *doc);
void lsp_handle_inlay_hint(const LspReq *req, const LspDoc *doc);
void lsp_handle_code_action(const LspReq *req, const LspDoc *doc);
void lsp_handle_rename(const LspReq *req, const LspDoc *doc);
