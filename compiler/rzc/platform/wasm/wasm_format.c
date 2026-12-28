#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char *buf;
    size_t cap;
    size_t pos;
} FmtOut;

static void fmt_put(FmtOut *o, char ch) {
    if (o->buf != NULL && o->pos + 1 < o->cap) { o->buf[o->pos] = ch; }
    o->pos++;
}

static void fmt_puts(FmtOut *o, const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) { fmt_put(o, s[i]); }
}

static void fmt_uint(FmtOut *o, unsigned long long v, int base, bool upper, int width, bool zero_pad) {
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char tmp[32];
    int len = 0;
    if (v == 0) {
        tmp[len++] = '0';
    } else {
        while (v > 0) {
            tmp[len++] = digits[v % (unsigned long long)base];
            v /= (unsigned long long)base;
        }
    }
    while (len < width) {
        fmt_put(o, zero_pad ? '0' : ' ');
        width--;
    }
    while (len > 0) {
        fmt_put(o, tmp[--len]);
    }
}

static void fmt_int(FmtOut *o, long long v, int width, bool zero_pad) {
    bool neg = v < 0;
    unsigned long long u = neg ? (0ULL - (unsigned long long)v) : (unsigned long long)v;
    char tmp[32];
    int len = 0;
    if (u == 0) {
        tmp[len++] = '0';
    } else {
        while (u > 0) {
            tmp[len++] = (char)('0' + (u % 10ULL));
            u /= 10ULL;
        }
    }
    int total = len + (neg ? 1 : 0);
    if (neg && zero_pad) {
        fmt_put(o, '-');
    }
    while (total < width) {
        fmt_put(o, zero_pad ? '0' : ' ');
        total++;
    }
    if (neg && !zero_pad) {
        fmt_put(o, '-');
    }
    while (len > 0) {
        fmt_put(o, tmp[--len]);
    }
}

static void fmt_double(FmtOut *o, double v, int prec) {
    if (isnan(v)) { fmt_puts(o, "nan", 3); return; }
    if (v < 0.0) { fmt_put(o, '-'); v = -v; }
    if (isinf(v)) { fmt_puts(o, "inf", 3); return; }
    if (prec < 0) prec = 6;
    if (prec > 9) prec = 9;
    unsigned long long ip = (unsigned long long)v;
    fmt_uint(o, ip, 10, false, 0, false);
    double rem = v - (double)ip;
    if (prec > 0 && rem > 1e-12) {
        fmt_put(o, '.');
        char fbuf[16];
        for (int i = 0; i < prec; i++) {
            rem *= 10.0;
            int d = (int)rem;
            if (d > 9) d = 9;
            fbuf[i] = (char)('0' + d);
            rem -= (double)d;
        }
        int flen = prec;
        while (flen > 1 && fbuf[flen - 1] == '0') {
            flen--;
        }
        fmt_puts(o, fbuf, (size_t)flen);
    }
}

int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) {
    FmtOut o = {buf, size, 0};
    for (const char *p = fmt; *p != '\0'; p++) {
        if (*p != '%') {
            fmt_put(&o, *p);
            continue;
        }
        p++;
        bool zero_pad = false;
        bool left_align = false;
        while (*p == '0' || *p == '-' || *p == '+' || *p == ' ') {
            if (*p == '0') zero_pad = true;
            if (*p == '-') left_align = true;
            p++;
        }
        int width = 0;
        if (*p == '*') {
            width = va_arg(ap, int);
            p++;
        } else {
            while (isdigit((unsigned char)*p)) {
                width = width * 10 + (*p - '0');
                p++;
            }
        }
        int prec = -1;
        if (*p == '.') {
            p++;
            if (*p == '*') {
                prec = va_arg(ap, int);
                p++;
            } else {
                prec = 0;
                while (isdigit((unsigned char)*p)) {
                    prec = prec * 10 + (*p - '0');
                    p++;
                }
            }
        }
        int lcount = 0;
        while (*p == 'l' || *p == 'z' || *p == 'h') {
            if (*p == 'l') lcount++;
            p++;
        }
        switch (*p) {
            case '%': fmt_put(&o, '%'); break;
            case 'c': fmt_put(&o, (char)va_arg(ap, int)); break;
            case 's': {
                const char *s = va_arg(ap, const char *);
                if (s == NULL) s = "(null)";
                size_t len = strlen(s);
                if (prec >= 0 && (size_t)prec < len) len = (size_t)prec;
                if (!left_align) { while ((int)len < width) { fmt_put(&o, ' '); width--; } }
                fmt_puts(&o, s, len);
                if (left_align) { while ((int)len < width) { fmt_put(&o, ' '); width--; } }
                break;
            }
            case 'd':
            case 'i': {
                long long v = lcount >= 2 ? va_arg(ap, long long) : lcount == 1 ? (long long)va_arg(ap, long) : (long long)va_arg(ap, int);
                fmt_int(&o, v, width, zero_pad);
                break;
            }
            case 'u': {
                unsigned long long v = lcount >= 2 ? va_arg(ap, unsigned long long) : lcount == 1 ? (unsigned long long)va_arg(ap, unsigned long) : (unsigned long long)va_arg(ap, unsigned int);
                fmt_uint(&o, v, 10, false, width, zero_pad);
                break;
            }
            case 'x':
            case 'X': {
                unsigned long long v = lcount >= 2 ? va_arg(ap, unsigned long long) : lcount == 1 ? (unsigned long long)va_arg(ap, unsigned long) : (unsigned long long)va_arg(ap, unsigned int);
                fmt_uint(&o, v, 16, *p == 'X', width, zero_pad);
                break;
            }
            case 'p': {
                uintptr_t v = (uintptr_t)va_arg(ap, void *);
                fmt_puts(&o, "0x", 2);
                fmt_uint(&o, (unsigned long long)v, 16, false, 0, false);
                break;
            }
            case 'f':
            case 'g':
            case 'G':
            case 'e':
            case 'E':
                fmt_double(&o, va_arg(ap, double), prec);
                break;
            default:
                if (*p != '\0') fmt_put(&o, *p);
                break;
        }
        if (*p == '\0') break;
    }
    if (buf != NULL && size > 0) {
        buf[o.pos < size ? o.pos : size - 1] = '\0';
    }
    return (int)o.pos;
}
