#include "driver/driver.h"

#ifdef RAZUM_ARM64_ENCODER
#include "checking/checking.h"
#include "common/diagnostics.h"

const Program *load_arm64_stdio(void) {
    static const char SOURCE[] = "import stdio.internal.arm64\n";
    const char *previous = diagnostic_source_path;
    LoadedProgram runtime = load_program("<rzc>/arm64-stdio.rz", SOURCE, sizeof SOURCE - 1, TARGET_LINUX, true, NULL);
    if (diagnostic_count == 0) {
        check_program(runtime.program, false);
    }
    diagnostic_source_path = previous;
    if (diagnostic_count != 0) {
        fatal_error("cannot load the ARM64 stdio runtime");
    }
    return runtime.program;
}
#endif
