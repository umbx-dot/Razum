#define _POSIX_C_SOURCE 200809L

#include "project.h"

#include <stdlib.h>

void rz_build_inputs_environment(const char *path) {
    int result = path == NULL ? unsetenv("RZ_BUILD_INPUTS") : setenv("RZ_BUILD_INPUTS", path, 1);
    if (result != 0) {
        rz_error("cannot configure compiler input tracking");
    }
}
