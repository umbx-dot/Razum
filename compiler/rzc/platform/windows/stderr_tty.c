#include "platform/process.h"

#include <io.h>
#include <stdio.h>

bool stderr_is_tty(void) {
    return _isatty(_fileno(stderr)) != 0;
}
