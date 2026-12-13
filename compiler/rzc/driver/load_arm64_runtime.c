#include "driver/driver.h"

#ifdef RAZUM_ARM64_ENCODER
#include "checking/checking.h"
#include "common/diagnostics.h"
#include <string.h>

const Program *load_arm64_runtime(const Program *program) {
    if (!program->arm64_stdio && !program->arm64_text) {
        return NULL;
    }
    const char *source = program->arm64_text ? "import stdio.internal.arm64\nimport text.internal.arm64\n" :
                                              "import stdio.internal.arm64\n";
    const char *previous = diagnostic_source_path;
    LoadedProgram runtime = load_program("<rzc>/arm64-runtime.rz", source, strlen(source), TARGET_LINUX, TARGET_CPU_ARM64, true, NULL);
    if (diagnostic_count == 0) {
        check_program(runtime.program, false);
    }
    diagnostic_source_path = previous;
    if (diagnostic_count != 0) {
        fatal_error("cannot load the ARM64 library runtime");
    }
    return runtime.program;
}
#endif
