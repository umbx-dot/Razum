#include "lsp/lsp.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int from_hex(char c) {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return -1;
}

char *lsp_uri_to_path(const char *uri) {
    if (uri == NULL) { return lsp_strdup("<input>"); }
    const char *p = uri;
    if (strncmp(p, "file://", 7) == 0) {
        p += 7;
    } else if (strncmp(p, "razum-library://", 16) == 0) {
        TextBuffer buf = {0};
        text_append(&buf, "<rzc>/");
        text_append(&buf, p + 16);
        return buf.data;
    } else if (strncmp(p, "razum-library:/", 15) == 0) {
        TextBuffer buf = {0};
        text_append(&buf, "<rzc>/");
        text_append(&buf, p + 15);
        return buf.data;
    }
    TextBuffer out = {0};
    while (*p != '\0') {
        if (*p == '%' && p[1] != '\0' && p[2] != '\0') {
            int hi = from_hex(p[1]), lo = from_hex(p[2]);
            if (hi >= 0 && lo >= 0) {
                char c = (char)((hi << 4) | lo);
                text_append_bytes(&out, &c, 1);
                p += 3;
                continue;
            }
        }
        text_append_bytes(&out, p, 1);
        p++;
    }
    if (out.data == NULL) { return lsp_strdup(""); }
#ifdef _WIN32
    if (out.length >= 3 && out.data[0] == '/' && isalpha((unsigned char)out.data[1]) && out.data[2] == ':') {
        memmove(out.data, out.data + 1, out.length);
    }
#endif
    return out.data;
}

char *lsp_path_to_uri(const char *path) {
    if (path == NULL) { return lsp_strdup("file:///"); }
    TextBuffer out = {0};
    if (strncmp(path, "<rzc>/", 6) == 0) {
        text_append(&out, "razum-library:/");
        text_append(&out, path + 6);
        return out.data;
    }
    text_append(&out, "file://");
    if (path[0] != '/') { text_append_bytes(&out, "/", 1); }
    for (const unsigned char *p = (const unsigned char *)path; *p != '\0'; p++) {
        if (*p == '\\') { text_append_bytes(&out, "/", 1); }
        else if (isalnum(*p) || *p == '/' || *p == '-' || *p == '_' || *p == '.' || *p == '~' || *p == ':') {
            text_append_bytes(&out, (const char *)p, 1);
        } else {
            char enc[4];
            snprintf(enc, sizeof enc, "%%%02X", *p);
            text_append_bytes(&out, enc, 3);
        }
    }
    return out.data;
}

bool lsp_same_path(const char *a, const char *b) {
    if (a == NULL || b == NULL) { return false; }
    if (a[0] == '.' && a[1] == '/') { a += 2; }
    if (b[0] == '.' && b[1] == '/') { b += 2; }
    return strcmp(a, b) == 0;
}

bool lsp_line_text(const LspDoc *doc, int line, const char **start, size_t *len) {
    if (doc == NULL || line < 0) { return false; }
    const char *p = doc->text;
    int cur = 0;
    while (*p != '\0' && cur < line) {
        if (*p == '\n') { cur++; }
        p++;
    }
    if (cur != line) { return false; }
    const char *end = p;
    while (*end != '\0' && *end != '\n' && *end != '\r') { end++; }
    *start = p;
    *len = (size_t)(end - p);
    return true;
}

static bool is_ident(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

bool lsp_word_at(const LspDoc *doc, int line, int ch, char *word, size_t wcap, char *owner, size_t ocap, int *out_start, int *out_end) {
    word[0] = '\0';
    owner[0] = '\0';
    const char *text = NULL;
    size_t len = 0;
    if (!lsp_line_text(doc, line, &text, &len)) { return false; }
    int pos = ch < 0 ? 0 : ch;
    if ((size_t)pos > len) { pos = (int)len; }
    if ((size_t)pos == len && pos > 0 && is_ident(text[pos - 1])) { pos--; }
    else if ((size_t)pos < len && !is_ident(text[pos]) && pos > 0 && is_ident(text[pos - 1])) { pos--; }
    if ((size_t)pos >= len || !is_ident(text[pos])) { return false; }
    int s = pos, e = pos;
    while (s > 0 && is_ident(text[s - 1])) { s--; }
    while ((size_t)e < len && is_ident(text[e])) { e++; }
    size_t wn = (size_t)(e - s) < wcap ? (size_t)(e - s) : wcap - 1;
    memcpy(word, text + s, wn);
    word[wn] = '\0';
    if (out_start != NULL) { *out_start = s; }
    if (out_end != NULL) { *out_end = e; }
    int b = s;
    while (b > 0 && (text[b - 1] == ' ' || text[b - 1] == '\t')) { b--; }
    if (b > 0 && text[b - 1] == '.') { b--; }
    else if (b >= 2 && text[b - 2] == '-' && text[b - 1] == '>') { b -= 2; }
    else { return true; }
    while (b > 0 && (text[b - 1] == ' ' || text[b - 1] == '\t')) { b--; }
    int oe = b;
    while (b > 0 && is_ident(text[b - 1])) { b--; }
    if (oe > b) {
        size_t on = (size_t)(oe - b) < ocap ? (size_t)(oe - b) : ocap - 1;
        memcpy(owner, text + b, on);
        owner[on] = '\0';
    }
    return true;
}
