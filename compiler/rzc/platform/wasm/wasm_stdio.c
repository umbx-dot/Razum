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

enum { DIAG_CAP = 65536, OUT_CAP = 65536 };
static char diag_buf[DIAG_CAP];
static size_t diag_len = 0;
static char out_buf[OUT_CAP];
static size_t out_len = 0;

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

void wasm_stdout_clear(void) {
    out_len = 0;
    out_buf[0] = '\0';
}

const char *wasm_stdout_data(void) {
    return out_buf;
}

size_t wasm_stdout_size(void) {
    return out_len;
}

static void buf_append(char *dst, size_t cap, size_t *len, const char *s, size_t n) {
    if (n == 0 || *len >= cap - 1) {
        return;
    }
    size_t avail = (cap - 1) - *len;
    if (n > avail) {
        n = avail;
    }
    memcpy(dst + *len, s, n);
    *len += n;
    dst[*len] = '\0';
}

static void stream_append(FILE *stream, const char *s, size_t n) {
    if (stream == stderr) {
        buf_append(diag_buf, DIAG_CAP, &diag_len, s, n);
    } else if (stream == stdout) {
        buf_append(out_buf, OUT_CAP, &out_len, s, n);
    }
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
    if (n > 0) {
        size_t len = (size_t)n < sizeof tmp - 1 ? (size_t)n : sizeof tmp - 1;
        stream_append(stream, tmp, len);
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
    if (s != NULL) {
        stream_append(stream, s, strlen(s));
    }
    return 0;
}

int fputc(int c, FILE *stream) {
    char ch = (char)c;
    stream_append(stream, &ch, 1);
    return c;
}

int puts(const char *s) {
    if (s != NULL) {
        stream_append(stdout, s, strlen(s));
    }
    char nl = '\n';
    stream_append(stdout, &nl, 1);
    return 0;
}

int putchar(int c) {
    return fputc(c, stdout);
}

size_t fwrite(const void *ptr, size_t size, size_t count, FILE *stream) {
    if (ptr != NULL) {
        stream_append(stream, (const char *)ptr, size * count);
    }
    return count;
}

int fflush(FILE *stream) { (void)stream; return 0; }
