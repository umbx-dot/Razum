#include <errno.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

__attribute__((import_module("env"), import_name("rzc_js_abort")))
extern _Noreturn void rzc_js_abort(int code);

int errno = 0;

_Noreturn void exit(int status) {
    rzc_js_abort(status);
}

_Noreturn void abort(void) {
    rzc_js_abort(134);
}

int setjmp(jmp_buf env) {
    (void)env;
    return 0;
}

_Noreturn void longjmp(jmp_buf env, int val) {
    (void)env;
    rzc_js_abort(val != 0 ? val : 1);
}

char *getenv(const char *name) {
    if (name != NULL && strcmp(name, "RZ_DIAGNOSTICS") == 0) {
        return "plain";
    }
    return NULL;
}

void qsort(void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *)) {
    unsigned char *arr = (unsigned char *)base;
    unsigned char tmp[128];
    unsigned char *buf = size <= sizeof tmp ? tmp : (unsigned char *)malloc(size);
    for (size_t i = 1; i < nmemb; i++) {
        memcpy(buf, arr + i * size, size);
        size_t j = i;
        while (j > 0 && compar(arr + (j - 1) * size, buf) > 0) {
            memcpy(arr + j * size, arr + (j - 1) * size, size);
            j--;
        }
        memcpy(arr + j * size, buf, size);
    }
}
