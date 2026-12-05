#include "backend.h"

#include <fcntl.h>
#include <io.h>
#include <locale.h>
#include <string.h>
#include <sys/stat.h>
#include <windows.h>

static int wide_path(const char *source, wchar_t *target) {
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, source, -1, target, ARC_FIELD);
}

int archive_load(ArchiveApi *api) {
    if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) { return ARC_IO; }
    setlocale(LC_CTYPE, ".UTF8");
    HMODULE library = LoadLibraryExW(L"archiveint.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (library == NULL) { return ARC_BACKEND; }
#define LOAD_ARCHIVE(name, type, args) do { \
    FARPROC address = GetProcAddress(library, #name); \
    if (address == NULL) { return ARC_BACKEND; } \
    memcpy(&api->name, &address, sizeof address); \
} while (0);
    ARCHIVE_API(LOAD_ARCHIVE)
#undef LOAD_ARCHIVE
    return ARC_OK;
}

int archive_read_open(ArchiveApi *api, NativeArchive *reader, const char *path) {
    wchar_t wide[ARC_FIELD];
    return wide_path(path, wide) > 0 ? api->archive_read_open_filename_w(reader, wide, ARC_CHUNK) : -1;
}

int archive_set_name(ArchiveApi *api, NativeEntry *entry, const char *name) {
    wchar_t wide[ARC_FIELD];
    if (wide_path(name, wide) <= 0) { return ARC_INVALID; }
    api->archive_entry_copy_pathname_w(entry, wide);
    return ARC_OK;
}

FILE *archive_source(const char *path, int64_t *size) {
    wchar_t wide[ARC_FIELD];
    FILE *file = wide_path(path, wide) > 0 ? _wfopen(wide, L"rb") : NULL;
    struct _stat64 info;
    if (file == NULL) { return NULL; }
    if (_fstat64(_fileno(file), &info) != 0 || (info.st_mode & _S_IFMT) != _S_IFREG || info.st_size < 0) {
        fclose(file);
        return NULL;
    }
    *size = info.st_size;
    return file;
}

int archive_output_begin(ArchiveOutput *output, const char *path) {
    wchar_t directory[ARC_FIELD];
    if (wide_path(path, directory) <= 0) { return ARC_INVALID; }
    wchar_t *name = NULL;
    DWORD length = GetFullPathNameW(directory, ARC_FIELD, output->final, &name);
    if (length == 0 || length >= ARC_FIELD || name == NULL || *name == L'\0') { return ARC_INVALID; }
    size_t prefix = (size_t)(name - output->final);
    wmemcpy(directory, output->final, prefix);
    directory[prefix] = L'\0';
    if (GetTempFileNameW(directory, L"rza", 0, output->stage) == 0) { return ARC_IO; }
    output->file = _wfopen(output->stage, L"wb");
    if (output->file == NULL) {
        DeleteFileW(output->stage);
        return ARC_IO;
    }
    return ARC_OK;
}

int archive_output_finish(ArchiveOutput *output, int status) {
    if (fclose(output->file) != 0 && status == ARC_OK) { status = ARC_IO; }
    if (status == ARC_OK) {
        if (MoveFileExW(output->stage, output->final, 0)) { return ARC_OK; }
        DWORD error = GetLastError();
        status = error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS ? ARC_EXISTS : ARC_IO;
    }
    DeleteFileW(output->stage);
    return status;
}
