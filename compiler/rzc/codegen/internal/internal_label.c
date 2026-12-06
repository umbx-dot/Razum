#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <limits.h>

#include "common/diagnostics.h"

int internal_label(InternalProgram *program) {
    if (program->label_count == INT_MAX) {
        fatal_error("too many labels for the internal encoder");
    }
    return program->label_count++;
}
#endif
