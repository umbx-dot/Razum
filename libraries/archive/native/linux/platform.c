#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64

#include "backend.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int archive_load(ArchiveApi *api) {
    setlocale(LC_CTYPE, "C.UTF-8");
    void *library = dlopen("libarchive.so.13", RTLD_NOW | RTLD_LOCAL);
    if (library == NULL) { return ARC_BACKEND; }
#define LOAD_ARCHIVE(name, type, args) do { \
    void *address = dlsym(library, #name); \
    if (address == NULL) { return ARC_BACKEND; } \
    memcpy(&api->name, &address, sizeof address); \
} while (0);
    ARCHIVE_API(LOAD_ARCHIVE)
#undef LOAD_ARCHIVE
    return ARC_OK;
}

int archive_read_open(ArchiveApi *api, NativeArchive *reader, const char *path) {
    return api->archive_read_open_filename(reader, path, ARC_CHUNK);
}

int archive_set_name(ArchiveApi *api, NativeEntry *entry, const char *name) {
    api->archive_entry_set_pathname_utf8(entry, name);
    return ARC_OK;
}

FILE *archive_source(const char *path, int64_t *size) {
    FILE *file = fopen(path, "rb");
    struct stat info;
    if (file == NULL) { return NULL; }
    if (fstat(fileno(file), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0) {
        fclose(file);
        return NULL;
    }
    *size = info.st_size;
    return file;
}

int archive_output_begin(ArchiveOutput *output, const char *path) {
    const char *slash = strrchr(path, '/');
    size_t length = slash == NULL ? 0 : (size_t)(slash - path + 1);
    static const char suffix[] = ".razum-archive-XXXXXX";
    if (length + sizeof suffix > sizeof output->stage) { return ARC_INVALID; }
    memcpy(output->stage, path, length);
    memcpy(output->stage + length, suffix, sizeof suffix);
    output->final = path;
    int fd = mkstemp(output->stage);
    if (fd < 0) { return ARC_IO; }
    output->file = fdopen(fd, "wb");
    if (output->file == NULL) {
        close(fd);
        unlink(output->stage);
        return ARC_IO;
    }
    return ARC_OK;
}

int archive_output_finish(ArchiveOutput *output, int status) {
    if (fclose(output->file) != 0 && status == ARC_OK) { status = ARC_IO; }
    if (status == ARC_OK) {
        if (renameat2(AT_FDCWD, output->stage, AT_FDCWD, output->final, RENAME_NOREPLACE) == 0) { return ARC_OK; }
        if (errno == ENOSYS || errno == EINVAL || errno == EOPNOTSUPP) {
            if (link(output->stage, output->final) == 0) {
                unlink(output->stage);
                return ARC_OK;
            }
        }
        status = errno == EEXIST ? ARC_EXISTS : ARC_IO;
    }
    unlink(output->stage);
    return status;
}
