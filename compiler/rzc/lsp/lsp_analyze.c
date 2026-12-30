#ifdef _WIN32
#include <io.h>
#else
#define _POSIX_C_SOURCE 200809L
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "lsp/lsp.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "checking/checking.h"
#include "common/arena.h"
#include "common/diagnostics.h"
#include "driver/driver.h"

static void add_diag(LspDoc *doc, int line, int col, int sev, const char *path, const char *msg) {
    LspDiag *grown = realloc(doc->diags, (size_t)(doc->diag_count + 1) * sizeof *grown);
    if (grown == NULL) { return; }
    doc->diags = grown;
    doc->diags[doc->diag_count++] = (LspDiag){
        .line = line > 0 ? line - 1 : 0,
        .col = col > 0 ? col - 1 : 0,
        .severity = sev,
        .path = lsp_strdup(path != NULL ? path : doc->path),
        .msg = lsp_strdup(msg != NULL ? msg : "error"),
    };
}

static void parse_diag_text(LspDoc *doc, char *buf) {
    char *line = buf;
    while (line != NULL && *line != '\0') {
        char *nl = strchr(line, '\n');
        if (nl != NULL) { *nl = '\0'; }
        size_t len = strlen(line);
        while (len > 0 && line[len - 1] == '\r') { line[--len] = '\0'; }
        if (len > 0 && strncmp(line, "stopping after ", 15) != 0) {
            const char *tag = strstr(line, ": error: ");
            int sev = 1;
            size_t tag_len = 9;
            if (tag == NULL) { tag = strstr(line, ": warning: "); sev = 2; tag_len = 11; }
            if (tag != NULL) {
                const char *msg = tag + tag_len;
                const char *c2 = tag;
                while (c2 > line && isdigit((unsigned char)c2[-1])) { c2--; }
                if (c2 > line && c2[-1] == ':') {
                    const char *c1 = c2 - 1;
                    while (c1 > line && isdigit((unsigned char)c1[-1])) { c1--; }
                    if (c1 > line && c1[-1] == ':') {
                        char *p = lsp_strndup(line, (size_t)((c1 - 1) - line));
                        add_diag(doc, (int)strtol(c1, NULL, 10), (int)strtol(c2, NULL, 10), sev, p, msg);
                        free(p);
                    } else {
                        add_diag(doc, 1, 1, sev, doc->path, msg);
                    }
                } else {
                    add_diag(doc, 1, 1, sev, doc->path, msg);
                }
            } else if (doc->diag_count < 32 && strncmp(line, "rzc:", 4) == 0) {
                add_diag(doc, 1, 1, 1, doc->path, line + 4);
            }
        }
        line = nl != NULL ? nl + 1 : NULL;
    }
}

static void parse_sym_text(LspDoc *doc, char *buf) {
    char *line = buf;
    while (line != NULL && *line != '\0') {
        char *nl = strchr(line, '\n');
        if (nl != NULL) { *nl = '\0'; }
        char *fields[8];
        int n = 0;
        char *p = line;
        fields[n++] = p;
        while (*p != '\0' && n < 8) {
            if (*p == '\t') { *p = '\0'; fields[n++] = p + 1; }
            p++;
        }
        if (n == 8) {
            LspSym *grown = realloc(doc->syms, (size_t)(doc->sym_count + 1) * sizeof *grown);
            if (grown != NULL) {
                doc->syms = grown;
                doc->syms[doc->sym_count++] = (LspSym){
                    .kind = lsp_strdup(fields[0]),
                    .name = lsp_strdup(fields[1]),
                    .detail = lsp_strdup(fields[2]),
                    .file = lsp_strdup(fields[3]),
                    .line = (int)strtol(fields[4], NULL, 10),
                    .col = (int)strtol(fields[5], NULL, 10),
                    .scope_start = (int)strtol(fields[6], NULL, 10),
                    .scope_end = (int)strtol(fields[7], NULL, 10),
                };
            }
        }
        line = nl != NULL ? nl + 1 : NULL;
    }
}

static char *read_tmp_all(FILE *fp) {
    if (fp == NULL) { return lsp_strdup(""); }
    fflush(fp);
    if (fseek(fp, 0, SEEK_END) != 0) { return lsp_strdup(""); }
    long sz = ftell(fp);
    if (sz <= 0) { return lsp_strdup(""); }
    rewind(fp);
    char *buf = malloc((size_t)sz + 1);
    if (buf == NULL) { return lsp_strdup(""); }
    size_t got = fread(buf, 1, (size_t)sz, fp);
    buf[got] = '\0';
    return buf;
}

typedef struct {
    const char *path;
    const char *text;
    size_t length;
    LoadedProgram loaded;
} AnalyzeCtx;

static void run_load(void *data) {
    AnalyzeCtx *ctx = data;
    ctx->loaded = load_program(ctx->path, ctx->text, ctx->length, host_target(), host_cpu(), true, NULL);
}

static void run_check(void *data) { check_program(((AnalyzeCtx *)data)->loaded.program, false); }

static void run_analysis_body(LspState *state, LspDoc *doc) {
    Arena job = {0};
    Arena *prev = arena_select(&job);
    free(import_folders.items);
    import_folders = (PointerList){0};
    if (state->root_path != NULL && state->root_path[0] != '\0') { list_push(&import_folders, state->root_path); }
    diagnostic_count = 0;
    AnalyzeCtx ctx = {.path = doc->path, .text = doc->text, .length = doc->length};
    bool loaded_ok = diagnostic_try(run_load, &ctx);
    if (loaded_ok && ctx.loaded.program != NULL) {
        if (diagnostic_count == 0) { diagnostic_try(run_check, &ctx); }
        print_symbols(ctx.loaded.program);
    }
    fflush(stdout);
    fflush(stderr);
    arena_clear(&job);
    arena_select(prev);
}

void lsp_analyze_doc(LspState *state, LspDoc *doc) {
    lsp_doc_free_analysis(doc);
    FILE *diag_fp = tmpfile();
    FILE *sym_fp = tmpfile();
    if (diag_fp == NULL || sym_fp == NULL) {
        if (diag_fp != NULL) { fclose(diag_fp); }
        if (sym_fp != NULL) { fclose(sym_fp); }
        doc->analyzed = true;
        return;
    }
#ifdef _WIN32
    int saved_err = _dup(2);
    int saved_out = _dup(1);
    fflush(stdout);
    fflush(stderr);
    _dup2(_fileno(diag_fp), 2);
    _dup2(_fileno(sym_fp), 1);
    _putenv("RZ_DIAGNOSTICS=plain");
    run_analysis_body(state, doc);
    if (saved_err >= 0) { _dup2(saved_err, 2); _close(saved_err); }
    if (saved_out >= 0) { _dup2(saved_out, 1); _close(saved_out); }
#else
    pid_t pid = fork();
    if (pid == 0) {
        dup2(fileno(diag_fp), STDERR_FILENO);
        dup2(fileno(sym_fp), STDOUT_FILENO);
        fclose(diag_fp);
        fclose(sym_fp);
        setenv("RZ_DIAGNOSTICS", "plain", 1);
        run_analysis_body(state, doc);
        _exit(diagnostic_count > 0 ? 1 : 0);
    }
    if (pid > 0) {
        int status = 0;
        waitpid(pid, &status, 0);
    }
#endif
    char *diag_text = read_tmp_all(diag_fp);
    char *sym_text = read_tmp_all(sym_fp);
    fclose(diag_fp);
    fclose(sym_fp);
    parse_diag_text(doc, diag_text);
    parse_sym_text(doc, sym_text);
    free(diag_text);
    free(sym_text);
    doc->analyzed = true;
}
