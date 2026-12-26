#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

double strtod(const char *s, char **endptr) {
    static const double P10[23] = {
        1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
        1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
    };
    const char *p = s;
    while (isspace((unsigned char)*p)) {
        p++;
    }
    double sign = 1.0;
    if (*p == '-') { sign = -1.0; p++; }
    else if (*p == '+') { p++; }
    uint64_t mant = 0;
    int digits = 0;
    int exp_adj = 0;
    bool any = false;
    while (isdigit((unsigned char)*p)) {
        any = true;
        if (digits < 19) {
            if (mant != 0 || *p != '0') {
                mant = mant * 10ULL + (uint64_t)(*p - '0');
                digits++;
            }
        } else {
            exp_adj++;
        }
        p++;
    }
    if (*p == '.') {
        p++;
        while (isdigit((unsigned char)*p)) {
            any = true;
            if (digits < 19) {
                if (mant != 0 || *p != '0') {
                    mant = mant * 10ULL + (uint64_t)(*p - '0');
                    digits++;
                }
                exp_adj--;
            }
            p++;
        }
    }
    int expv = 0;
    if (any && (*p == 'e' || *p == 'E')) {
        const char *ep = p + 1;
        int esign = 1;
        if (*ep == '-') { esign = -1; ep++; }
        else if (*ep == '+') { ep++; }
        if (isdigit((unsigned char)*ep)) {
            while (isdigit((unsigned char)*ep)) {
                if (expv < 10000) expv = expv * 10 + (*ep - '0');
                ep++;
            }
            expv *= esign;
            p = ep;
        }
    }
    if (endptr != NULL) {
        *endptr = (char *)(any ? p : s);
    }
    if (mant == 0) {
        return sign < 0.0 ? -0.0 : 0.0;
    }
    double val = (double)mant;
    int e = expv + exp_adj;
    if (e + digits - 1 > 308) {
        errno = ERANGE;
        return sign * HUGE_VAL;
    }
    if (e + digits - 1 < -324) {
        return sign < 0.0 ? -0.0 : 0.0;
    }
    if (e > 0) {
        while (e > 22) {
            int step = e >= 300 ? 300 : (e >= 100 ? 100 : 22);
            if (step == 300) val *= 1e300;
            else if (step == 100) val *= 1e100;
            else val *= 1e22;
            e -= step;
        }
        val *= P10[e];
    } else if (e < 0) {
        int ne = -e;
        while (ne > 22) {
            int step = ne >= 300 ? 300 : (ne >= 100 ? 100 : 22);
            if (step == 300) val /= 1e300;
            else if (step == 100) val /= 1e100;
            else val /= 1e22;
            ne -= step;
        }
        val /= P10[ne];
    }
    if (isinf(val)) {
        if (expv + exp_adj + digits - 1 == 308 && mant <= 17976931348623158ULL) {
            val = 1.7976931348623157e+308;
        } else {
            errno = ERANGE;
        }
    }
    return sign * val;
}

double fabs(double x) { return x < 0.0 ? -x : x; }
double sqrt(double x) { return __builtin_sqrt(x); }
double floor(double x) { return __builtin_floor(x); }
double ceil(double x) { return __builtin_ceil(x); }
int isnan(double x) { return x != x; }
int isinf(double x) { return x == INFINITY || x == -INFINITY; }
int isfinite(double x) { return !isnan(x) && !isinf(x); }
