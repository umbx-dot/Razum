#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

static unsigned long long parse_uint_base(const char *s, char **endptr, int base, bool *neg_out) {
    const char *p = s;
    while (isspace((unsigned char)*p)) {
        p++;
    }
    bool neg = false;
    if (*p == '-') {
        neg = true;
        p++;
    } else if (*p == '+') {
        p++;
    }
    if (base == 0) {
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
            base = 16;
            p += 2;
        } else if (p[0] == '0') {
            base = 8;
        } else {
            base = 10;
        }
    } else if (base == 16 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        p += 2;
    }
    unsigned long long acc = 0;
    bool any = false;
    bool overflow = false;
    unsigned long long cutoff = ULLONG_MAX / (unsigned long long)base;
    unsigned long long cutlim = ULLONG_MAX % (unsigned long long)base;
    for (; *p != '\0'; p++) {
        int d = -1;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if (*p >= 'a' && *p <= 'z') d = *p - 'a' + 10;
        else if (*p >= 'A' && *p <= 'Z') d = *p - 'A' + 10;
        if (d < 0 || d >= base) {
            break;
        }
        any = true;
        if (acc > cutoff || (acc == cutoff && (unsigned long long)d > cutlim)) {
            overflow = true;
        } else {
            acc = acc * (unsigned long long)base + (unsigned long long)d;
        }
    }
    if (endptr != NULL) {
        *endptr = (char *)(any ? p : s);
    }
    if (overflow) {
        errno = ERANGE;
        acc = ULLONG_MAX;
    }
    *neg_out = neg;
    return acc;
}

unsigned long long strtoull(const char *s, char **endptr, int base) {
    bool neg = false;
    unsigned long long v = parse_uint_base(s, endptr, base, &neg);
    return neg ? (0ULL - v) : v;
}

unsigned long strtoul(const char *s, char **endptr, int base) {
    return (unsigned long)strtoull(s, endptr, base);
}

long long strtoll(const char *s, char **endptr, int base) {
    bool neg = false;
    unsigned long long v = parse_uint_base(s, endptr, base, &neg);
    if (neg) {
        if (v > (unsigned long long)LLONG_MAX + 1ULL) {
            errno = ERANGE;
            return LLONG_MIN;
        }
        return v == (unsigned long long)LLONG_MAX + 1ULL ? LLONG_MIN : -(long long)v;
    }
    if (v > (unsigned long long)LLONG_MAX) {
        errno = ERANGE;
        return LLONG_MAX;
    }
    return (long long)v;
}

long strtol(const char *s, char **endptr, int base) {
    return (long)strtoll(s, endptr, base);
}

int atoi(const char *s) {
    return (int)strtoll(s, NULL, 10);
}
