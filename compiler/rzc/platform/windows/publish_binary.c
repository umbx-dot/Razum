#include "platform/filesystem.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <stdint.h>
#include <windows.h>

bool publish_binary(const char *output, const char *temporary, const char *data, size_t length, bool executable) {
    (void)executable;
    if (length > UINT32_MAX) {
        return false;
    }
    HANDLE file = CreateFileA(temporary, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD count = 0;
    bool written = WriteFile(file, data, (DWORD)length, &count, NULL) != 0 && count == length;
    written = CloseHandle(file) != 0 && written;
    if (written && MoveFileExA(temporary, output, MOVEFILE_REPLACE_EXISTING) != 0) {
        return true;
    }
    DeleteFileA(temporary);
    return false;
}
#endif
