#include "project.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/input_hash.h"
#include "common/input_list_hash.h"
#include "platform/filesystem.h"

struct RzInputEntry {
    const char *path;
    uint64_t key;
    PathKind kind;
    char listing;
    bool read;
    const char *digest;
};

static RzInputEntry **find_entry(RzInputCache *cache, const char *path, char listing, uint64_t key) {
    size_t index = (size_t)key & (cache->capacity - 1);
    while (cache->entries[index] != NULL) {
        RzInputEntry *entry = cache->entries[index];
        if (entry->key == key && entry->listing == listing && strcmp(entry->path, path) == 0) {
            break;
        }
        index = (index + 1) & (cache->capacity - 1);
    }
    return &cache->entries[index];
}

static RzInputEntry *lookup(RzInputCache *cache, const char *path, char listing) {
    if (cache->count >= cache->capacity / 2) {
        RzInputCache previous = *cache;
        cache->capacity = previous.capacity == 0 ? 128 : previous.capacity * 2;
        cache->entries = arena_alloc(cache->capacity * sizeof *cache->entries);
        for (size_t index = 0; index < previous.capacity; index++) {
            RzInputEntry *entry = previous.entries[index];
            if (entry != NULL) {
                *find_entry(cache, entry->path, entry->listing, entry->key) = entry;
            }
        }
    }
    uint64_t key = input_hash(INPUT_HASH_SEED ^ (unsigned char)listing, path, strlen(path));
    RzInputEntry **slot = find_entry(cache, path, listing, key);
    if (*slot == NULL) {
        RzInputEntry *entry = arena_alloc(sizeof *entry);
        entry->path = arena_copy_text(path, strlen(path));
        entry->key = key;
        entry->listing = listing;
        entry->kind = path_kind(path);
        *slot = entry;
        cache->count++;
    }
    return *slot;
}

static bool file_matches(RzInputEntry *entry, const char *expected) {
    if (entry->kind != PATH_FILE) {
        return false;
    }
    if (!entry->read) {
        entry->read = true;
        FILE *file = fopen(entry->path, "rb");
        if (file != NULL) {
            uint64_t hash = INPUT_HASH_SEED;
            unsigned char bytes[16384];
            for (size_t count = fread(bytes, 1, sizeof bytes, file); count > 0;
                 count = fread(bytes, 1, sizeof bytes, file)) {
                hash = input_hash(hash, bytes, count);
            }
            bool okay = ferror(file) == 0;
            if (fclose(file) == 0 && okay) {
                entry->digest = rz_format("%016llx", (unsigned long long)hash);
            }
        }
    }
    return entry->digest != NULL && memcmp(entry->digest, expected, 16) == 0;
}

static bool listing_matches(RzInputEntry *entry, const char *expected) {
    if (!entry->read) {
        entry->read = true;
        PointerList paths = {0};
        list_files(entry->path, input_list_extension(entry->listing), input_list_recursive(entry->listing), &paths);
        uint64_t hash = input_list_hash(entry->kind, &paths, 0);
        free(paths.items);
        entry->digest = rz_format("%016llx", (unsigned long long)hash);
    }
    return memcmp(entry->digest, expected, 16) == 0;
}

bool rz_inputs_match(RzInputCache *cache, char *receipt) {
    if (*receipt != 'F') {
        return false;
    }
    for (char *line = receipt; *line != '\0';) {
        char *end = strchr(line, '\n');
        if (end == NULL) {
            return false;
        }
        char kind = line[0];
        bool listing = kind == INPUT_RAZUM_TREE || kind == INPUT_ASSEMBLY_TREE || kind == INPUT_MODULE_FOLDER;
        bool hashed = listing || kind == 'F';
        size_t length = (size_t)(end - line);
        if (hashed ? length < 19 || line[17] != ' ' : length < 2 || (kind != 'f' && kind != 'd')) {
            return false;
        }
        *end = '\0';
        RzInputEntry *entry = lookup(cache, line + (hashed ? 18 : 1), listing ? kind : 0);
        bool matches = listing ? listing_matches(entry, line + 1)
                     : kind == 'F' ? file_matches(entry, line + 1)
                     : kind == 'f' ? entry->kind != PATH_FILE : entry->kind != PATH_DIRECTORY;
        *end = '\n';
        if (!matches) {
            return false;
        }
        line = end + 1;
    }
    return true;
}
