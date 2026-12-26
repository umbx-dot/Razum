#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern unsigned char __heap_base;

__attribute__((import_module("env"), import_name("rzc_js_abort")))
extern _Noreturn void rzc_js_abort(int code);

static size_t heap_cursor = 0;

void wasm_heap_reset(void) {
    heap_cursor = ((size_t)(uintptr_t)&__heap_base + 15u) & ~(size_t)15u;
}

static void ensure_memory(size_t end) {
    size_t current = (size_t)__builtin_wasm_memory_size(0) * 65536u;
    if (end <= current) {
        return;
    }
    size_t needed_pages = ((end - current) + 65535u) / 65536u;
    if (needed_pages < 16u) {
        needed_pages = 16u;
    }
    if (__builtin_wasm_memory_grow(0, needed_pages) == (size_t)-1) {
        rzc_js_abort(137);
    }
}

void *malloc(size_t size) {
    if (heap_cursor == 0) {
        wasm_heap_reset();
    }
    size_t aligned = (size + 15u) & ~(size_t)15u;
    size_t total = aligned + 16u;
    size_t base = heap_cursor;
    ensure_memory(base + total);
    heap_cursor = base + total;
    size_t *hdr = (size_t *)(uintptr_t)base;
    hdr[0] = size;
    hdr[1] = 0;
    return (void *)(uintptr_t)(base + 16u);
}

void *calloc(size_t count, size_t size) {
    size_t total = count * size;
    void *p = malloc(total);
    if (p != NULL && total > 0) {
        memset(p, 0, total);
    }
    return p;
}

void *realloc(void *ptr, size_t size) {
    if (ptr == NULL) {
        return malloc(size);
    }
    size_t *hdr = (size_t *)((unsigned char *)ptr - 16);
    size_t old_size = hdr[0];
    if (size <= old_size) {
        hdr[0] = size;
        return ptr;
    }
    void *next = malloc(size);
    if (next != NULL && old_size > 0) {
        memcpy(next, ptr, old_size);
    }
    return next;
}

void free(void *ptr) {
    (void)ptr;
}
