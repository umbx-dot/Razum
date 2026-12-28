#include "common/suggest.h"

#include <string.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
static int name_distance(const char *a, const char *b, int limit) {
    return rzc_name_distance((uint8_t *)a, (int32_t)strlen(a), (uint8_t *)b, (int32_t)strlen(b), (int32_t)limit);
}
#else
static char lower_ascii(char ch) {
    return ch >= 'A' && ch <= 'Z' ? (char)(ch + ('a' - 'A')) : ch;
}

static int min3(int a, int b, int c) {
    int ab = a < b ? a : b;
    return ab < c ? ab : c;
}

static int name_distance(const char *a, const char *b, int limit) {
    size_t la = strlen(a);
    size_t lb = strlen(b);
    if (la == 0 || lb == 0 || la > 64 || lb > 64) {
        return limit + 1;
    }
    size_t diff = la > lb ? la - lb : lb - la;
    if ((int)diff * 2 > limit) {
        return limit + 1;
    }
    int prev[65];
    int curr[65];
    for (size_t j = 0; j <= lb; j++) {
        prev[j] = (int)j * 2;
    }
    for (size_t i = 1; i <= la; i++) {
        curr[0] = (int)i * 2;
        int row_min = curr[0];
        for (size_t j = 1; j <= lb; j++) {
            int sub = a[i - 1] == b[j - 1] ? 0 :
                      lower_ascii(a[i - 1]) == lower_ascii(b[j - 1]) ? 1 : 2;
            curr[j] = min3(prev[j] + 2, curr[j - 1] + 2, prev[j - 1] + sub);
            if (curr[j] < row_min) {
                row_min = curr[j];
            }
        }
        if (row_min > limit) {
            return limit + 1;
        }
        memcpy(prev, curr, (lb + 1) * sizeof(int));
    }
    return prev[lb];
}
#endif

void suggest_init(Suggestion *state, const char *target) {
    size_t len = target != NULL ? strlen(target) : 0;
    state->best = NULL;
    state->limit = len <= 2 ? 2 : len <= 5 ? 4 : 6;
    state->best_score = state->limit + 1;
}

void suggest_consider(Suggestion *state, const char *target, const char *candidate) {
    if (target == NULL || candidate == NULL || candidate[0] == '@' ||
        strncmp(candidate, "__rz_", 5) == 0 || strncmp(candidate, "__os_", 5) == 0 ||
        strncmp(candidate, "__http_", 7) == 0 || strncmp(candidate, "__fmt_", 6) == 0) {
        return;
    }
    if (strcmp(target, candidate) == 0) {
        return;
    }
    int score = name_distance(target, candidate, state->limit);
    if (score < state->best_score) {
        state->best_score = score;
        state->best = candidate;
    }
}

const char *v3_syntax_hint(const char *name) {
    if (strcmp(name, "null") == 0) return "use 'nil' in Razum 0.4";
    if (strcmp(name, "long") == 0) return "use 'int' (or 'i64') in Razum 0.4";
    if (strcmp(name, "double") == 0) return "use 'float' (or 'f64') in Razum 0.4";
    if (strcmp(name, "ulong") == 0) return "use 'u64' in Razum 0.4";
    if (strcmp(name, "uint") == 0) return "use 'u32' in Razum 0.4";
    if (strcmp(name, "short") == 0) return "use 'i16' in Razum 0.4";
    if (strcmp(name, "ushort") == 0) return "use 'u16' in Razum 0.4";
    if (strcmp(name, "sbyte") == 0) return "use 'i8' in Razum 0.4";
    if (strcmp(name, "owned") == 0 || strcmp(name, "borrow") == 0) {
        return "Razum 0.4 manages ownership automatically; remove 'owned'/'borrow'";
    }
    if (strcmp(name, "unsafe") == 0) return "Razum 0.4 does not require 'unsafe' blocks";
    return NULL;
}

const char *missing_import_hint(const char *name) {
    static const char *const PACKAGES[] = {
        "fmt", "os", "net", "http", "time", "stdio", "threads",
        "json", "math", "crypt", "filesystem", "text", "process", "archive",
        "array", "gui", "android", "flag", "log", "url", "regex",
        "csv", "toml", "yaml", "sql", "image", "testing",
    };
    for (size_t i = 0; i < sizeof PACKAGES / sizeof PACKAGES[0]; i++) {
        if (strcmp(name, PACKAGES[i]) == 0) {
            return PACKAGES[i];
        }
    }
    return NULL;
}
