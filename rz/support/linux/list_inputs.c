#define _DEFAULT_SOURCE
#define _XOPEN_SOURCE 700
#include "project.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int compare(const void *left, const void *right) {
    return strcmp(*(const char *const *)left, *(const char *const *)right);
}

static bool collect(const char *folder, const char *excluded, PointerList *paths) {
    DIR *dir = opendir(folder);
    if (dir == NULL) return false;
    bool ok = true;
    while (true) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (entry == NULL) {
            ok = errno == 0;
            break;
        }
        const char *name = entry->d_name;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || strcmp(name, ".git") == 0) continue;
        const char *suffix = strrchr(name, '.');
        bool source = suffix != NULL && suffix != name && (strcmp(suffix, ".rz") == 0 || strcmp(suffix, ".asm") == 0);
        if (entry->d_type == DT_REG && !source) continue;
        const char *path = rz_join(folder, name);
        if (excluded != NULL && strcmp(path, excluded) == 0) continue;
        bool directory = entry->d_type == DT_DIR;
        if (entry->d_type == DT_UNKNOWN) {
            struct stat info;
            if (lstat(path, &info) != 0 || (!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode))) {
                ok = false;
                break;
            }
            directory = S_ISDIR(info.st_mode);
        } else if (!directory && entry->d_type != DT_REG) {
            ok = false;
            break;
        }
        if (directory) {
            if (!collect(path, excluded, paths)) {
                ok = false;
                break;
            }
        } else if (source) {
            rz_add_argument(paths, path);
        }
    }
    closedir(dir);
    return ok;
}

bool rz_list_inputs(const char *folder, const char *excluded, PointerList *paths) {
    bool ok = collect(folder, excluded, paths);
    if (paths->count > 1) {
        qsort(paths->items, (size_t)paths->count, sizeof paths->items[0], compare);
    }
    return ok;
}
