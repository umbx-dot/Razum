#include "lsp/lsp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *lsp_strdup(const char *s) {
    if (s == NULL) { return NULL; }
    return lsp_strndup(s, strlen(s));
}

char *lsp_strndup(const char *s, size_t n) {
    char *copy = malloc(n + 1);
    if (copy == NULL) { return NULL; }
    memcpy(copy, s, n);
    copy[n] = '\0';
    return copy;
}

bool lsp_parse_request(const char *json, LspReq *req) {
    memset(req, 0, sizeof *req);
    const char *id = lsp_json_obj_get(json, "id");
    if (id != NULL && *id != 'n') {
        req->has_id = true;
        if (*id == '"') {
            char *s = lsp_json_parse_string(id, NULL);
            req->id_is_str = true;
            if (s != NULL) { snprintf(req->id_str, sizeof req->id_str, "%s", s); free(s); }
        } else {
            req->id_num = strtol(id, NULL, 10);
        }
    }
    const char *method = lsp_json_obj_get(json, "method");
    if (method != NULL && *method == '"') {
        char *m = lsp_json_parse_string(method, NULL);
        if (m != NULL) { snprintf(req->method, sizeof req->method, "%s", m); free(m); }
    }
    const char *params = lsp_json_obj_get(json, "params");
    if (params == NULL || *params != '{') { return req->method[0] != '\0'; }
    const char *root_uri = lsp_json_obj_get(params, "rootUri");
    if (root_uri != NULL && *root_uri == '"') { req->root_uri = lsp_json_parse_string(root_uri, NULL); }
    const char *td = lsp_json_obj_get(params, "textDocument");
    if (td != NULL) {
        const char *u = lsp_json_obj_get(td, "uri");
        if (u != NULL && *u == '"') { req->uri = lsp_json_parse_string(u, NULL); }
        const char *t = lsp_json_obj_get(td, "text");
        if (t != NULL && *t == '"') { req->text = lsp_json_parse_string(t, NULL); }
        lsp_json_get_int(lsp_json_obj_get(td, "version"), &req->version);
    }
    const char *changes = lsp_json_obj_get(params, "contentChanges");
    if (changes != NULL) {
        const char *c0 = lsp_json_arr_get(changes, 0);
        const char *t = lsp_json_obj_get(c0, "text");
        if (t != NULL && *t == '"') { free(req->text); req->text = lsp_json_parse_string(t, NULL); }
    }
    const char *pos = lsp_json_obj_get(params, "position");
    if (pos != NULL) {
        lsp_json_get_int(lsp_json_obj_get(pos, "line"), &req->line);
        lsp_json_get_int(lsp_json_obj_get(pos, "character"), &req->character);
    }
    const char *nn = lsp_json_obj_get(params, "newName");
    if (nn != NULL && *nn == '"') { req->new_name = lsp_json_parse_string(nn, NULL); }
    const char *rng = lsp_json_obj_get(params, "range");
    if (rng != NULL) {
        lsp_json_get_int(lsp_json_obj_get(lsp_json_obj_get(rng, "start"), "line"), &req->range_start_line);
        lsp_json_get_int(lsp_json_obj_get(lsp_json_obj_get(rng, "end"), "line"), &req->range_end_line);
    }
    const char *ctx = lsp_json_obj_get(params, "context");
    const char *diags = ctx != NULL ? lsp_json_obj_get(ctx, "diagnostics") : NULL;
    if (diags != NULL) {
        for (int i = 0; i < 16; i++) {
            const char *d = lsp_json_arr_get(diags, i);
            if (d == NULL) { break; }
            const char *m = lsp_json_obj_get(d, "message");
            if (m != NULL && *m == '"') { req->diag_msgs[req->diag_count++] = lsp_json_parse_string(m, NULL); }
        }
    }
    return req->method[0] != '\0';
}

void lsp_req_free(LspReq *req) {
    free(req->uri);
    free(req->root_uri);
    free(req->text);
    free(req->new_name);
    for (int i = 0; i < req->diag_count; i++) { free(req->diag_msgs[i]); }
    memset(req, 0, sizeof *req);
}

char *lsp_read_message(void) {
    char line[512];
    size_t content_len = 0;
    bool got_len = false;
    while (fgets(line, (int)sizeof line, stdin) != NULL) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) { line[--len] = '\0'; }
        if (len == 0) { break; }
        if (strncmp(line, "Content-Length:", 15) == 0 || strncmp(line, "content-length:", 15) == 0) {
            content_len = (size_t)strtoul(line + 15, NULL, 10);
            got_len = true;
        }
    }
    if (!got_len || content_len == 0) { return NULL; }
    char *buf = malloc(content_len + 1);
    if (buf == NULL) { return NULL; }
    if (fread(buf, 1, content_len, stdin) != content_len) { free(buf); return NULL; }
    buf[content_len] = '\0';
    return buf;
}

void lsp_write_json(const char *body) {
    fprintf(stdout, "Content-Length: %zu\r\n\r\n%s", strlen(body), body);
    fflush(stdout);
}

static void append_id(TextBuffer *buf, const LspReq *req) {
    if (!req->has_id) {
        text_append(buf, "null");
    } else if (req->id_is_str) {
        lsp_json_escape(buf, req->id_str);
    } else {
        char num[32];
        snprintf(num, sizeof num, "%ld", req->id_num);
        text_append(buf, num);
    }
}

void lsp_write_result(const LspReq *req, const char *result_json) {
    TextBuffer buf = {0};
    text_append(&buf, "{\"jsonrpc\":\"2.0\",\"id\":");
    append_id(&buf, req);
    text_append(&buf, ",\"result\":");
    text_append(&buf, result_json != NULL ? result_json : "null");
    text_append(&buf, "}");
    lsp_write_json(buf.data);
    free(buf.data);
}

void lsp_write_notify(const char *method, const char *params_json) {
    TextBuffer buf = {0};
    text_append(&buf, "{\"jsonrpc\":\"2.0\",\"method\":");
    lsp_json_escape(&buf, method);
    text_append(&buf, ",\"params\":");
    text_append(&buf, params_json != NULL ? params_json : "{}");
    text_append(&buf, "}");
    lsp_write_json(buf.data);
    free(buf.data);
}

void lsp_write_error(const LspReq *req, int code, const char *msg) {
    TextBuffer buf = {0};
    char code_buf[32];
    snprintf(code_buf, sizeof code_buf, "%d", code);
    text_append(&buf, "{\"jsonrpc\":\"2.0\",\"id\":");
    append_id(&buf, req);
    text_append(&buf, ",\"error\":{\"code\":");
    text_append(&buf, code_buf);
    text_append(&buf, ",\"message\":");
    lsp_json_escape(&buf, msg);
    text_append(&buf, "}}");
    lsp_write_json(buf.data);
    free(buf.data);
}
