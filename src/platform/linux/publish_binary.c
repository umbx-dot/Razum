#define _POSIX_C_SOURCE 200809L

#include "platform/filesystem.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

bool publish_binary(const char *output, const char *temporary, const char *data, size_t length, bool executable) {
    int descriptor = open(temporary, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (descriptor < 0) {
        return false;
    }
    FILE *file = fdopen(descriptor, "wb");
    bool written = false;
    if (file == NULL) {
        close(descriptor);
    } else {
        written = fwrite(data, 1, length, file) == length;
        written = fclose(file) == 0 && written;
    }
    if (written && (!executable || make_executable(temporary)) && rename(temporary, output) == 0) {
        return true;
    }
    unlink(temporary);
    return false;
}
#endif
