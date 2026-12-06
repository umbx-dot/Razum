#include "backend.h"

#include <string.h>

int archive_list_entries(ArchiveApi *api, const char *path, int64_t limit) {
    NativeArchive *reader = archive_reader(api, path, 0);
    if (reader == NULL) { return ARC_FORMAT; }
    int status = ARC_OK;
    for (int64_t index = 0; status == ARC_OK; index++) {
        NativeEntry *entry = NULL;
        int next = api->archive_read_next_header(reader, &entry);
        if (next == ARC_NATIVE_EOF) { break; }
        if (next != ARC_NATIVE_OK) { status = ARC_FORMAT; break; }
        if (index == limit) { status = ARC_LIMIT; break; }
        const char *name = api->archive_entry_pathname_utf8(entry);
        if (name == NULL || *name == '\0') { status = ARC_FORMAT; break; }
        size_t width = strlen(name);
        if (width >= ARC_NAME) { status = ARC_LIMIT; break; }
        uint32_t size = (uint32_t)width;
        int64_t bytes = api->archive_entry_size_is_set(entry) ? api->archive_entry_size(entry) : -1;
        unsigned type = api->archive_entry_filetype(entry);
        unsigned char kind = type == ARC_NATIVE_DIR ? 2 :
            type == ARC_NATIVE_FILE && api->archive_entry_hardlink(entry) == NULL ? 1 : 3;
        if (fwrite(&size, sizeof size, 1, stdout) != 1 || fwrite(&kind, 1, 1, stdout) != 1 ||
            fwrite(&bytes, sizeof bytes, 1, stdout) != 1 || fwrite(name, 1, width, stdout) != width) {
            status = ARC_IO;
        } else if (api->archive_read_data_skip(reader) != ARC_NATIVE_OK) {
            status = ARC_FORMAT;
        }
    }
    if (fflush(stdout) != 0 && status == ARC_OK) { status = ARC_IO; }
    api->archive_read_free(reader);
    return status;
}
