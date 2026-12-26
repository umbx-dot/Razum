#include "platform/process.h"

#include <unistd.h>

bool stderr_is_tty(void) {
    return isatty(STDERR_FILENO) != 0;
}
