#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

struct FILE {
    int id;
};

static struct FILE file_stdin = {0};
static struct FILE file_stdout = {1};
static struct FILE file_stderr = {2};

FILE *stdin = &file_stdin;
FILE *stdout = &file_stdout;
FILE *stderr = &file_stderr;

enum { DIAG_CAP = 65536 };
static char diag_buf[DIAG_CAP];
static size_t diag_len = 0;

void wasm_diag_clear(void) {
    diag_len = 0;
    diag_buf[0] = '\0';
}

const char *wasm_diag_data(void) {
    return diag_buf;
}

size_t wasm_diag_size(void) {
    return diag_len;
}

static void diag_append(const char *s, size_t n) {
    if (n == 0 || diag_len >= DIAG_CAP - 1) {
        return;
    }
    size_t avail = (DIAG_CAP - 1) - diag_len;
    if (n > avail) {
        n = avail;
    }
    memcpy(diag_buf + diag_len, s, n);
    diag_len += n;
    diag_buf[diag_len] = '\0';
}

int snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return r;
}

int sprintf(char *buf, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, 65536, fmt, ap);
    va_end(ap);
    return r;
}

int vfprintf(FILE *stream, const char *fmt, va_list ap) {
    char tmp[2048];
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    if (stream == stderr && n > 0) {
        size_t len = (size_t)n < sizeof tmp - 1 ? (size_t)n : sizeof tmp - 1;
        diag_append(tmp, len);
    }
    return n;
}

int fprintf(FILE *stream, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vfprintf(stream, fmt, ap);
    va_end(ap);
    return r;
}

int printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vfprintf(stdout, fmt, ap);
    va_end(ap);
    return r;
}

int fputs(const char *s, FILE *stream) {
    if (stream == stderr && s != NULL) {
        diag_append(s, strlen(s));
    }
    return 0;
}

int fputc(int c, FILE *stream) {
    if (stream == stderr) {
        char ch = (char)c;
        diag_append(&ch, 1);
    }
    return c;
}

int puts(const char *s) { (void)s; return 0; }
int putchar(int c) { return c; }

size_t fwrite(const void *ptr, size_t size, size_t count, FILE *stream) {
    if (stream == stderr && ptr != NULL) {
        diag_append((const char *)ptr, size * count);
    }
    return count;
}

int fflush(FILE *stream) { (void)stream; return 0; }
