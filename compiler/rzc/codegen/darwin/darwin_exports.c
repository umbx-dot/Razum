#include "codegen/darwin/darwin.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

typedef struct TrieNode {
    uint8_t ch;
    bool is_export;
    uint64_t rva;
    uint32_t offset;
    uint32_t size;
    struct TrieNode *child;
    struct TrieNode *next;
} TrieNode;

static uint32_t uleb_size(uint64_t v) {
    uint32_t n = 1;
    while (v >= 0x80u) {
        v >>= 7;
        n++;
    }
    return n;
}

static uint8_t *put_uleb(uint8_t *p, uint64_t v) {
    do {
        uint8_t b = (uint8_t)(v & 0x7fu);
        v >>= 7;
        if (v != 0) {
            b |= 0x80u;
        }
        *p++ = b;
    } while (v != 0);
    return p;
}

static TrieNode *find_or_add_child(TrieNode *parent, uint8_t ch) {
    TrieNode **slot = &parent->child;
    while (*slot != NULL && (*slot)->ch < ch) {
        slot = &(*slot)->next;
    }
    if (*slot != NULL && (*slot)->ch == ch) {
        return *slot;
    }
    TrieNode *node = arena_alloc(sizeof *node);
    memset(node, 0, sizeof *node);
    node->ch = ch;
    node->next = *slot;
    *slot = node;
    return node;
}

static uint32_t layout_trie(TrieNode *node, uint32_t cursor) {
    node->offset = cursor;
    uint32_t term = node->is_export ? 1u + uleb_size(node->rva) : 0u;
    uint32_t sz = uleb_size(term) + term + 1u;
    for (TrieNode *c = node->child; c != NULL; c = c->next) {
        sz += 2u + uleb_size(c->offset);
    }
    node->size = sz;
    cursor += sz;
    for (TrieNode *c = node->child; c != NULL; c = c->next) {
        cursor = layout_trie(c, cursor);
    }
    return cursor;
}

static void emit_trie(const TrieNode *node, uint8_t *base) {
    uint8_t *p = base + node->offset;
    uint32_t term = node->is_export ? 1u + uleb_size(node->rva) : 0u;
    p = put_uleb(p, term);
    if (node->is_export) {
        *p++ = 0u;
        p = put_uleb(p, node->rva);
    }
    uint8_t count = 0;
    for (const TrieNode *c = node->child; c != NULL; c = c->next) {
        count++;
    }
    *p++ = count;
    for (const TrieNode *c = node->child; c != NULL; c = c->next) {
        *p++ = c->ch;
        *p++ = 0u;
        p = put_uleb(p, c->offset);
    }
    for (const TrieNode *c = node->child; c != NULL; c = c->next) {
        emit_trie(c, base);
    }
}

TextBuffer darwin_build_exports_trie(const MachOExport *exports, size_t count) {
    if (count == 0) {
        uint8_t *empty = arena_alloc(8u);
        memset(empty, 0, 8u);
        return (TextBuffer){.data = (char *)empty, .length = 8u, .capacity = 8u};
    }
    TrieNode *root = arena_alloc(sizeof *root);
    memset(root, 0, sizeof *root);
    for (size_t i = 0; i < count; i++) {
        TrieNode *cur = root;
        for (const uint8_t *s = (const uint8_t *)exports[i].name; *s != 0; s++) {
            cur = find_or_add_child(cur, *s);
        }
        cur->is_export = true;
        cur->rva = exports[i].rva;
    }
    uint32_t total = 0;
    for (int pass = 0; pass < 8; pass++) {
        uint32_t next = layout_trie(root, 0u);
        if (next == total) {
            break;
        }
        total = next;
    }
    size_t padded = ((size_t)total + 7u) & ~(size_t)7u;
    uint8_t *buf = arena_alloc(padded);
    memset(buf, 0, padded);
    emit_trie(root, buf);
    return (TextBuffer){.data = (char *)buf, .length = padded, .capacity = padded};
}

static int compare_exports(const void *a, const void *b) {
    return strcmp(((const MachOExport *)a)->name, ((const MachOExport *)b)->name);
}

static void w32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void w64(uint8_t *p, uint64_t v) {
    w32(p, (uint32_t)(v));
    w32(p + 4, (uint32_t)(v >> 32));
}

void darwin_build_symtab(const MachOExport *exports, size_t count, uint64_t base,
                         TextBuffer *syms, TextBuffer *strs) {
    if (count == 0) {
        uint8_t *empty = arena_alloc(8u);
        memset(empty, 0, 8u);
        *syms = (TextBuffer){0};
        *strs = (TextBuffer){.data = (char *)empty, .length = 8u, .capacity = 8u};
        return;
    }
    MachOExport *sorted = arena_alloc(count * sizeof *sorted);
    memcpy(sorted, exports, count * sizeof *sorted);
    qsort(sorted, count, sizeof *sorted, compare_exports);
    size_t str_cap = 1u;
    for (size_t i = 0; i < count; i++) {
        str_cap += strlen(sorted[i].name) + 1u;
    }
    size_t str_len = (str_cap + 7u) & ~(size_t)7u;
    if (str_len < 8u) {
        str_len = 8u;
    }
    uint8_t *str_buf = arena_alloc(str_len);
    memset(str_buf, 0, str_len);
    uint8_t *sym_buf = arena_alloc(count * 16u);
    memset(sym_buf, 0, count * 16u);
    uint32_t cursor = 1u;
    for (size_t i = 0; i < count; i++) {
        size_t n = strlen(sorted[i].name) + 1u;
        memcpy(str_buf + cursor, sorted[i].name, n);
        uint8_t *e = sym_buf + i * 16u;
        w32(e + 0, cursor);
        e[4] = 0x0fu;
        e[5] = sorted[i].sect;
        e[6] = 0u;
        e[7] = 0u;
        w64(e + 8, base + sorted[i].rva);
        cursor += (uint32_t)n;
    }
    *syms = (TextBuffer){.data = (char *)sym_buf, .length = count * 16u, .capacity = count * 16u};
    *strs = (TextBuffer){.data = (char *)str_buf, .length = str_len, .capacity = str_len};
}
