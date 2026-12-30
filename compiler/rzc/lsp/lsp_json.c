#include "lsp/lsp.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *skip_ws(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
        p++;
    }
    return p;
}

static int hex_val(char c) {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return -1;
}

static void append_utf8(TextBuffer *out, unsigned long cp) {
    char b[4];
    if (cp < 0x80) {
        b[0] = (char)cp;
        text_append_bytes(out, b, 1);
    } else if (cp < 0x800) {
        b[0] = (char)(0xC0 | (cp >> 6));
        b[1] = (char)(0x80 | (cp & 0x3F));
        text_append_bytes(out, b, 2);
    } else if (cp < 0x10000) {
        b[0] = (char)(0xE0 | (cp >> 12));
        b[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        b[2] = (char)(0x80 | (cp & 0x3F));
        text_append_bytes(out, b, 3);
    } else {
        b[0] = (char)(0xF0 | (cp >> 18));
        b[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        b[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        b[3] = (char)(0x80 | (cp & 0x3F));
        text_append_bytes(out, b, 4);
    }
}

char *lsp_json_parse_string(const char *p, const char **end_out) {
    p = skip_ws(p);
    if (*p != '"') { return NULL; }
    p++;
    TextBuffer buf = {0};
    while (*p != '\0' && *p != '"') {
        if (*p == '\\' && p[1] != '\0') {
            p++;
            switch (*p) {
                case '"': text_append_bytes(&buf, "\"", 1); break;
                case '\\': text_append_bytes(&buf, "\\", 1); break;
                case '/': text_append_bytes(&buf, "/", 1); break;
                case 'b': text_append_bytes(&buf, "\b", 1); break;
                case 'f': text_append_bytes(&buf, "\f", 1); break;
                case 'n': text_append_bytes(&buf, "\n", 1); break;
                case 'r': text_append_bytes(&buf, "\r", 1); break;
                case 't': text_append_bytes(&buf, "\t", 1); break;
                case 'u': {
                    unsigned long cp = 0;
                    int ok = 1;
                    for (int i = 0; i < 4; i++) {
                        int d = p[1] != '\0' ? hex_val(p[1]) : -1;
                        if (d < 0) { ok = 0; break; }
                        cp = (cp << 4) | (unsigned long)d;
                        p++;
                    }
                    if (ok) { append_utf8(&buf, cp); }
                    break;
                }
                default: text_append_bytes(&buf, p, 1); break;
            }
            p++;
        } else {
            text_append_bytes(&buf, p, 1);
            p++;
        }
    }
    if (*p == '"') { p++; }
    if (end_out != NULL) { *end_out = p; }
    return buf.data != NULL ? buf.data : lsp_strdup("");
}

static const char *skip_json_value(const char *p) {
    p = skip_ws(p);
    if (*p == '"') {
        p++;
        while (*p != '\0' && *p != '"') {
            if (*p == '\\' && p[1] != '\0') { p++; }
            p++;
        }
        return *p == '"' ? p + 1 : p;
    }
    if (*p == '{' || *p == '[') {
        int depth = 1;
        p++;
        while (*p != '\0' && depth > 0) {
            if (*p == '"') { p = skip_json_value(p); continue; }
            if (*p == '{' || *p == '[') { depth++; }
            else if (*p == '}' || *p == ']') { depth--; }
            p++;
        }
        return p;
    }
    while (*p != '\0' && *p != ',' && *p != '}' && *p != ']' && !isspace((unsigned char)*p)) { p++; }
    return p;
}

const char *lsp_json_obj_get(const char *obj, const char *key) {
    if (obj == NULL) { return NULL; }
    const char *p = skip_ws(obj);
    if (*p != '{') { return NULL; }
    p++;
    while (*p != '\0') {
        p = skip_ws(p);
        if (*p == '}') { return NULL; }
        if (*p == ',') { p++; continue; }
        const char *after = NULL;
        char *k = lsp_json_parse_string(p, &after);
        if (k == NULL) { return NULL; }
        p = skip_ws(after);
        if (*p != ':') { free(k); return NULL; }
        p = skip_ws(p + 1);
        if (strcmp(k, key) == 0) { free(k); return p; }
        free(k);
        p = skip_json_value(p);
    }
    return NULL;
}

const char *lsp_json_arr_get(const char *arr, int index) {
    if (arr == NULL) { return NULL; }
    const char *p = skip_ws(arr);
    if (*p != '[') { return NULL; }
    p++;
    for (int i = 0; *p != '\0'; i++) {
        p = skip_ws(p);
        if (*p == ']') { return NULL; }
        if (i == index) { return p; }
        p = skip_ws(skip_json_value(p));
        if (*p == ',') { p++; }
    }
    return NULL;
}

bool lsp_json_get_int(const char *val, int *out) {
    if (val == NULL) { return false; }
    val = skip_ws(val);
    if (*val != '-' && !isdigit((unsigned char)*val)) { return false; }
    *out = (int)strtol(val, NULL, 10);
    return true;
}

void lsp_json_escape(TextBuffer *out, const char *s) {
    text_append_bytes(out, "\"", 1);
    if (s != NULL) {
        for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; p++) {
            switch (*p) {
                case '"': text_append_bytes(out, "\\\"", 2); break;
                case '\\': text_append_bytes(out, "\\\\", 2); break;
                case '\b': text_append_bytes(out, "\\b", 2); break;
                case '\f': text_append_bytes(out, "\\f", 2); break;
                case '\n': text_append_bytes(out, "\\n", 2); break;
                case '\r': text_append_bytes(out, "\\r", 2); break;
                case '\t': text_append_bytes(out, "\\t", 2); break;
                default:
                    if (*p < 0x20) {
                        char esc[8];
                        snprintf(esc, sizeof esc, "\\u%04x", *p);
                        text_append_bytes(out, esc, 6);
                    } else {
                        text_append_bytes(out, (const char *)p, 1);
                    }
                    break;
            }
        }
    }
    text_append_bytes(out, "\"", 1);
}

void lsp_append_pos(TextBuffer *out, int line, int col) {
    char buf[64];
    snprintf(buf, sizeof buf, "{\"line\":%d,\"character\":%d}", line < 0 ? 0 : line, col < 0 ? 0 : col);
    text_append(out, buf);
}
