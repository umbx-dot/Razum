#include "backend.h"

#include <string.h>

int main(void) {
    ArchiveApi api;
    int status = archive_load(&api);
    if (status != ARC_OK) { return status; }
    char operation[4];
    char path[ARC_FIELD];
    if (!archive_field(operation, sizeof operation) || !archive_field(path, sizeof path)) { return ARC_INVALID; }
    int64_t limit = 0;
    if (strcmp(operation, "P") == 0) {
        int64_t format = 0;
        if (!archive_number(&format) || format < ARC_ZIP || format > ARC_GZIP || !archive_number(&limit)) { return ARC_INVALID; }
        return archive_write_files(&api, path, (int)format, limit);
    }
    if (strcmp(operation, "L") == 0) {
        if (!archive_number(&limit)) { return ARC_INVALID; }
        return archive_list_entries(&api, path, limit);
    }
    int raw = strcmp(operation, "G") == 0;
    char name[ARC_FIELD];
    char output[ARC_FIELD];
    if ((!raw && (strcmp(operation, "X") != 0 || !archive_field(name, sizeof name))) ||
        !archive_field(output, sizeof output) || !archive_number(&limit)) { return ARC_INVALID; }
    return archive_copy_entry(&api, path, raw ? NULL : name, output, limit);
}
