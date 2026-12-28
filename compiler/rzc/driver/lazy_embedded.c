#include "driver/driver.h"

#include <string.h>

#include "common/arena.h"

static uint32_t hash_span(const char *s, size_t len) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; i++) {
        h = (h ^ (unsigned char)s[i]) * 16777619u;
    }
    return h;
}

static bool ident_char_start(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool ident_char_part(unsigned char c) {
    return ident_char_start(c) || (c >= '0' && c <= '9');
}

static void ident_set_grow(IdentSet *set) {
    int next = set->capacity == 0 ? 512 : set->capacity * 2;
    IdentEntry *buckets = arena_alloc((size_t)next * sizeof *buckets);
    memset(buckets, 0, (size_t)next * sizeof *buckets);
    uint32_t mask = (uint32_t)(next - 1);
    for (int i = 0; i < set->capacity; i++) {
        if (set->buckets[i].text == NULL) {
            continue;
        }
        uint32_t slot = set->buckets[i].hash & mask;
        while (buckets[slot].text != NULL) {
            slot = (slot + 1) & mask;
        }
        buckets[slot] = set->buckets[i];
    }
    set->buckets = buckets;
    set->capacity = next;
}

static void ident_set_add(IdentSet *set, const char *s, size_t len) {
    if (len < 2 || len > 64) {
        return;
    }
    if (set->capacity == 0 || set->count * 2 >= set->capacity) {
        ident_set_grow(set);
    }
    uint32_t h = hash_span(s, len);
    uint32_t mask = (uint32_t)(set->capacity - 1);
    uint32_t slot = h & mask;
    while (set->buckets[slot].text != NULL) {
        if (set->buckets[slot].hash == h && set->buckets[slot].len == len &&
            memcmp(set->buckets[slot].text, s, len) == 0) {
            return;
        }
        slot = (slot + 1) & mask;
    }
    set->buckets[slot] = (IdentEntry){s, len, h};
    set->count++;
}

bool ident_set_has(const IdentSet *set, const char *s, size_t len) {
    if (set->capacity == 0 || len == 0) {
        return false;
    }
    uint32_t h = hash_span(s, len);
    uint32_t mask = (uint32_t)(set->capacity - 1);
    uint32_t slot = h & mask;
    while (set->buckets[slot].text != NULL) {
        if (set->buckets[slot].hash == h && set->buckets[slot].len == len &&
            memcmp(set->buckets[slot].text, s, len) == 0) {
            return true;
        }
        slot = (slot + 1) & mask;
    }
    return false;
}

void ident_set_scan(IdentSet *set, const char *text, size_t length) {
    size_t i = 0;
    while (i < length) {
        unsigned char c = (unsigned char)text[i];
        if (c == '/' && i + 1 < length && text[i + 1] == '/') {
            i += 2;
            while (i < length && text[i] != '\n') {
                i++;
            }
            continue;
        }
        if (c == '/' && i + 1 < length && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < length && !(text[i] == '*' && text[i + 1] == '/')) {
                i++;
            }
            i += (i + 1 < length) ? 2 : 1;
            continue;
        }
        if (ident_char_start(c)) {
            size_t start = i++;
            while (i < length && ident_char_part((unsigned char)text[i])) {
                i++;
            }
            ident_set_add(set, text + start, i - start);
            continue;
        }
        i++;
    }
}

bool embedded_symbols_match(const IdentSet *set, const char *symbols) {
    if (symbols == NULL || symbols[0] == '\0') {
        return false;
    }
    if (symbols[0] == '*') {
        return true;
    }
    const char *p = symbols;
    while (*p != '\0') {
        while (*p == ' ') {
            p++;
        }
        const char *start = p;
        while (*p != '\0' && *p != ' ') {
            p++;
        }
        if (p > start && ident_set_has(set, start, (size_t)(p - start))) {
            return true;
        }
    }
    return false;
}
