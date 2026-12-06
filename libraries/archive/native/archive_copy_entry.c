#include "backend.h"

#include <string.h>

static int copy_entry(ArchiveApi *api, NativeArchive *reader, NativeEntry *entry, const char *path, int64_t limit) {
    if (api->archive_entry_filetype(entry) != ARC_NATIVE_FILE || api->archive_entry_hardlink(entry) != NULL ||
        api->archive_entry_is_encrypted(entry) != 0) { return ARC_UNSUPPORTED; }
    int64_t known_size = api->archive_entry_size_is_set(entry) ? api->archive_entry_size(entry) : -1;
    if (known_size > limit) { return ARC_LIMIT; }
    ArchiveOutput output;
    int status = archive_output_begin(&output, path);
    if (status != ARC_OK) { return status; }
    unsigned char data[ARC_CHUNK];
    int64_t total = 0;
    for (;;) {
        intptr_t count = api->archive_read_data(reader, data, sizeof data);
        if (count == 0) { break; }
        if (count < 0 || count > (intptr_t)sizeof data) { status = ARC_FORMAT; break; }
        if (count > limit - total) { status = ARC_LIMIT; break; }
        if (fwrite(data, 1, (size_t)count, output.file) != (size_t)count) { status = ARC_IO; break; }
        total += count;
    }
    if (status == ARC_OK && known_size >= 0 && known_size != total) { status = ARC_FORMAT; }
    return archive_output_finish(&output, status);
}

int archive_copy_entry(ArchiveApi *api, const char *path, const char *name, const char *destination, int64_t limit) {
    NativeArchive *reader = archive_reader(api, path, name == NULL);
    if (reader == NULL) { return ARC_FORMAT; }
    int status = ARC_MISSING;
    for (;;) {
        NativeEntry *entry = NULL;
        int next = api->archive_read_next_header(reader, &entry);
        if (next == ARC_NATIVE_EOF) {
            if (name == NULL) {
                ArchiveOutput output;
                status = archive_output_begin(&output, destination);
                if (status == ARC_OK) { status = archive_output_finish(&output, ARC_OK); }
            }
            break;
        }
        if (next != ARC_NATIVE_OK) { status = ARC_FORMAT; break; }
        const char *entry_name = api->archive_entry_pathname_utf8(entry);
        if (name == NULL || (entry_name != NULL && strcmp(entry_name, name) == 0)) {
            status = copy_entry(api, reader, entry, destination, limit);
            break;
        }
        if (api->archive_read_data_skip(reader) != ARC_NATIVE_OK) { status = ARC_FORMAT; break; }
    }
    api->archive_read_free(reader);
    return status;
}
