#ifndef RAZUM_ARCHIVE_API_H
#define RAZUM_ARCHIVE_API_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>

typedef struct archive NativeArchive;
typedef struct archive_entry NativeEntry;
typedef intptr_t ArchiveWrite(NativeArchive *, void *, const void *, size_t);

#define ARCHIVE_API(X) \
    X(archive_read_new, NativeArchive *, (void)) \
    X(archive_read_support_filter_gzip, int, (NativeArchive *)) \
    X(archive_read_support_format_zip, int, (NativeArchive *)) \
    X(archive_read_support_format_tar, int, (NativeArchive *)) \
    X(archive_read_support_format_7zip, int, (NativeArchive *)) \
    X(archive_read_support_format_rar, int, (NativeArchive *)) \
    X(archive_read_support_format_rar5, int, (NativeArchive *)) \
    X(archive_read_support_format_raw, int, (NativeArchive *)) \
    X(archive_read_support_format_empty, int, (NativeArchive *)) \
    X(archive_read_open_filename, int, (NativeArchive *, const char *, size_t)) \
    X(archive_read_open_filename_w, int, (NativeArchive *, const wchar_t *, size_t)) \
    X(archive_filter_code, int, (NativeArchive *, int)) \
    X(archive_read_next_header, int, (NativeArchive *, NativeEntry **)) \
    X(archive_read_data_skip, int, (NativeArchive *)) \
    X(archive_read_data, intptr_t, (NativeArchive *, void *, size_t)) \
    X(archive_read_free, int, (NativeArchive *)) \
    X(archive_entry_pathname_utf8, const char *, (NativeEntry *)) \
    X(archive_entry_size_is_set, int, (NativeEntry *)) \
    X(archive_entry_size, int64_t, (NativeEntry *)) \
    X(archive_entry_filetype, unsigned int, (NativeEntry *)) \
    X(archive_entry_hardlink, const char *, (NativeEntry *)) \
    X(archive_entry_is_encrypted, int, (NativeEntry *)) \
    X(archive_entry_new, NativeEntry *, (void)) \
    X(archive_entry_free, void, (NativeEntry *)) \
    X(archive_entry_set_pathname_utf8, void, (NativeEntry *, const char *)) \
    X(archive_entry_copy_pathname_w, void, (NativeEntry *, const wchar_t *)) \
    X(archive_entry_set_size, void, (NativeEntry *, int64_t)) \
    X(archive_entry_set_filetype, void, (NativeEntry *, unsigned int)) \
    X(archive_entry_set_perm, void, (NativeEntry *, unsigned int)) \
    X(archive_write_new, NativeArchive *, (void)) \
    X(archive_write_set_format_zip, int, (NativeArchive *)) \
    X(archive_write_set_format_option, int, (NativeArchive *, const char *, const char *, const char *)) \
    X(archive_write_set_format_pax_restricted, int, (NativeArchive *)) \
    X(archive_write_set_format_7zip, int, (NativeArchive *)) \
    X(archive_write_set_format_raw, int, (NativeArchive *)) \
    X(archive_write_add_filter_gzip, int, (NativeArchive *)) \
    X(archive_write_set_bytes_per_block, int, (NativeArchive *, int)) \
    X(archive_write_open, int, (NativeArchive *, void *, int (*)(NativeArchive *, void *), ArchiveWrite *, int (*)(NativeArchive *, void *))) \
    X(archive_write_header, int, (NativeArchive *, NativeEntry *)) \
    X(archive_write_data, intptr_t, (NativeArchive *, const void *, size_t)) \
    X(archive_write_close, int, (NativeArchive *)) \
    X(archive_write_fail, int, (NativeArchive *)) \
    X(archive_write_free, int, (NativeArchive *))

typedef struct {
#define DECLARE_ARCHIVE(name, type, args) type (*name) args;
    ARCHIVE_API(DECLARE_ARCHIVE)
#undef DECLARE_ARCHIVE
} ArchiveApi;

#endif
