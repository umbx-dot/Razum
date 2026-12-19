#include "driver/driver.h"

#if defined(RAZUM_ARM64_ENCODER) || defined(RAZUM_RISCV64_ENCODER)
#include "checking/checking.h"
#include "common/arena.h"
#include "common/diagnostics.h"
#include <string.h>

const Program *load_linux_runtime(const Program *program) {
    if (!program->native_stdio && !program->native_text && !program->arm64_sync_output) {
        return NULL;
    }
    static const char stdio[] = "import stdio.internal.arm64\n";
    static const char text[] = "import text.internal.arm64\n";
    static const char sync[] = "import stdio.internal.arm64_sync\n";
    char source[sizeof stdio + sizeof text + sizeof sync] = "";
    if (program->native_stdio || program->native_text) {
        strcat(source, stdio);
    }
    if (program->native_text) {
        strcat(source, text);
    }
    if (program->arm64_sync_output) {
        strcat(source, sync);
    }
    size_t length = strlen(source);
    const char *previous = diagnostic_source_path;
    LoadedProgram runtime = load_program("<rzc>/linux-runtime.rz", arena_copy_text(source, length), length,
                                         TARGET_LINUX, program->cpu, true, NULL);
    if (diagnostic_count == 0) {
        check_program(runtime.program, false);
    }
    diagnostic_source_path = previous;
    if (diagnostic_count != 0) {
        fatal_error("cannot load the Linux library runtime");
    }
    return runtime.program;
}
#endif
