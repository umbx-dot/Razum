#include "project.h"

#include <stdlib.h>

void rz_build_inputs_environment(const char *path) {
    if (_putenv_s("RZ_BUILD_INPUTS", path == NULL ? "" : path) != 0) {
        rz_error("cannot configure compiler input tracking");
    }
}
