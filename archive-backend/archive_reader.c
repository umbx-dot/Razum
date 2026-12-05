#include "backend.h"

NativeArchive *archive_reader(ArchiveApi *api, const char *path, int raw) {
    NativeArchive *reader = api->archive_read_new();
    if (reader == NULL) { return NULL; }
    int supported = api->archive_read_support_filter_gzip(reader);
    if (raw) {
        supported |= api->archive_read_support_format_raw(reader) | api->archive_read_support_format_empty(reader);
    } else {
        supported |= api->archive_read_support_format_zip(reader);
        supported |= api->archive_read_support_format_tar(reader);
        supported |= api->archive_read_support_format_7zip(reader);
        supported |= api->archive_read_support_format_rar(reader);
        supported |= api->archive_read_support_format_rar5(reader);
    }
    if (supported != ARC_NATIVE_OK || archive_read_open(api, reader, path) != ARC_NATIVE_OK ||
        (raw && api->archive_filter_code(reader, 0) != ARC_FILTER_GZIP)) {
        api->archive_read_free(reader);
        return NULL;
    }
    return reader;
}
