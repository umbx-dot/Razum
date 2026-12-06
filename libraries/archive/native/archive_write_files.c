#include "backend.h"

#include <string.h>

static int supported_name(const char *name) {
    if (*name == '\0' || strpbrk(name, ":\\") != NULL) { return 0; }
    for (const char *segment = name;;) {
        size_t size = strcspn(segment, "/");
        if (size == 0 || (size == 1 && segment[0] == '.') || (size == 2 && memcmp(segment, "..", 2) == 0)) { return 0; }
        if (segment[size] == '\0') { return 1; }
        segment += size + 1;
    }
}

static int write_file(ArchiveApi *api, NativeArchive *writer, const char *source, const char *name) {
    int64_t size = 0;
    FILE *file = archive_source(source, &size);
    if (file == NULL) { return ARC_IO; }
    NativeEntry *entry = api->archive_entry_new();
    if (entry == NULL) { fclose(file); return ARC_BACKEND; }
    int status = archive_set_name(api, entry, name);
    api->archive_entry_set_filetype(entry, ARC_NATIVE_FILE);
    api->archive_entry_set_perm(entry, 0644);
    api->archive_entry_set_size(entry, size);
    if (status == ARC_OK && api->archive_write_header(writer, entry) != ARC_NATIVE_OK) { status = ARC_FORMAT; }
    api->archive_entry_free(entry);
    unsigned char data[ARC_CHUNK];
    while (status == ARC_OK && size > 0) {
        size_t want = size < (int64_t)sizeof data ? (size_t)size : sizeof data;
        if (fread(data, 1, want, file) != want) { status = ARC_IO; break; }
        for (size_t offset = 0; offset < want;) {
            intptr_t count = api->archive_write_data(writer, data + offset, want - offset);
            if (count <= 0 || count > (intptr_t)(want - offset)) { status = ARC_IO; break; }
            offset += (size_t)count;
        }
        size -= (int64_t)want;
    }
    if (status == ARC_OK && (fgetc(file) != EOF || ferror(file))) { status = ARC_IO; }
    fclose(file);
    return status;
}

static intptr_t write_output(NativeArchive *writer, void *context, const void *data, size_t size) {
    (void)writer;
    return fwrite(data, 1, size, context) == size ? (intptr_t)size : -1;
}

static int create_format(ArchiveApi *api, NativeArchive *writer, int format) {
    switch (format) {
    case ARC_ZIP:
        if (api->archive_write_set_format_zip(writer) != ARC_NATIVE_OK) { return -1; }
        return api->archive_write_set_format_option(writer, "zip", "hdrcharset", "UTF-8");
    case ARC_TAR: return api->archive_write_set_format_pax_restricted(writer);
    case ARC_TGZ: return api->archive_write_set_format_pax_restricted(writer) | api->archive_write_add_filter_gzip(writer);
    case ARC_7Z: return api->archive_write_set_format_7zip(writer);
    case ARC_GZIP: return api->archive_write_set_format_raw(writer) | api->archive_write_add_filter_gzip(writer);
    default: return -1;
    }
}

int archive_write_files(ArchiveApi *api, const char *path, int format, int64_t count) {
    if (count < 1 || count > 1024 || (format == ARC_GZIP && count != 1)) { return ARC_INVALID; }
    NativeArchive *writer = api->archive_write_new();
    if (writer == NULL) { return ARC_BACKEND; }
    if (create_format(api, writer, format) != ARC_NATIVE_OK || api->archive_write_set_bytes_per_block(writer, 0) != ARC_NATIVE_OK) {
        api->archive_write_free(writer);
        return ARC_UNSUPPORTED;
    }
    ArchiveOutput output;
    int status = archive_output_begin(&output, path);
    if (status != ARC_OK) { api->archive_write_free(writer); return status; }
    if (api->archive_write_open(writer, output.file, NULL, write_output, NULL) != ARC_NATIVE_OK) { status = ARC_IO; }
    for (int64_t index = 0; index < count && status == ARC_OK; index++) {
        char source[ARC_FIELD];
        char name[ARC_NAME + 1];
        if (!archive_field(source, sizeof source) || !archive_field(name, sizeof name) || !supported_name(name)) {
            status = ARC_INVALID;
        } else {
            status = write_file(api, writer, source, name);
        }
    }
    if (status == ARC_OK && api->archive_write_close(writer) != ARC_NATIVE_OK) { status = ARC_IO; }
    if (status != ARC_OK) { api->archive_write_fail(writer); }
    if (api->archive_write_free(writer) != ARC_NATIVE_OK && status == ARC_OK) { status = ARC_IO; }
    return archive_output_finish(&output, status);
}
