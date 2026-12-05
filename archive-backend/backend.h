#ifndef RAZUM_ARCHIVE_BACKEND_H
#define RAZUM_ARCHIVE_BACKEND_H

#include "archive_api.h"

enum {
    ARC_OK, ARC_INVALID, ARC_IO, ARC_FORMAT, ARC_LIMIT, ARC_MISSING,
    ARC_EXISTS, ARC_BACKEND, ARC_UNSUPPORTED,
    ARC_FIELD = 4097, ARC_NAME = 1024, ARC_CHUNK = 65536,
    ARC_ZIP = 1, ARC_TAR = 2, ARC_TGZ = 3, ARC_7Z = 4, ARC_GZIP = 5,
    ARC_NATIVE_OK = 0, ARC_NATIVE_EOF = 1, ARC_FILTER_GZIP = 1,
    ARC_NATIVE_FILE = 0100000, ARC_NATIVE_DIR = 0040000
};

typedef struct {
    FILE *file;
#ifdef _WIN32
    wchar_t stage[ARC_FIELD];
    wchar_t final[ARC_FIELD];
#else
    char stage[ARC_FIELD];
    const char *final;
#endif
} ArchiveOutput;

int archive_load(ArchiveApi *api);
int archive_read_open(ArchiveApi *api, NativeArchive *reader, const char *path);
int archive_set_name(ArchiveApi *api, NativeEntry *entry, const char *name);
FILE *archive_source(const char *path, int64_t *size);
int archive_output_begin(ArchiveOutput *output, const char *path);
int archive_output_finish(ArchiveOutput *output, int status);
int archive_field(char *destination, size_t capacity);
int archive_number(int64_t *value);
int archive_list_entries(ArchiveApi *api, const char *path, int64_t limit);
int archive_copy_entry(ArchiveApi *api, const char *path, const char *name, const char *destination, int64_t limit);
int archive_write_files(ArchiveApi *api, const char *path, int format, int64_t count);
NativeArchive *archive_reader(ArchiveApi *api, const char *path, int raw);

#endif
