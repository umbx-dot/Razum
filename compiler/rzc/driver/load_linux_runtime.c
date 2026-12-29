#include "driver/driver.h"

#if defined(RAZUM_ARM64_ENCODER) || defined(RAZUM_RISCV64_ENCODER)
#include "checking/checking.h"
#include "common/arena.h"
#include "common/diagnostics.h"
#include <string.h>

const Program *load_linux_runtime(const Program *program) {
    bool is_linux32 = false;
#ifdef RAZUM_LINUX32_ENCODER
    is_linux32 = linux32_cpu(program->cpu);
#endif
    if (!is_linux32 && !program->native_stdio && !program->native_text && !program->arm64_sync_output) {
        return NULL;
    }
    static const char stdio[] = "    stdio.internal.arm64\n";
    static const char text[] = "    text.internal.arm64\n";
    static const char sync[] = "    stdio.internal.arm64_sync\n";
    static const char softfloat[] = "    math.internal.softfloat\n";
    static const char linux32[] = "    stdio.internal.linux32\n";
    char source[32 + sizeof stdio + sizeof text + sizeof sync + sizeof softfloat + sizeof linux32] = "import (\n";
    if (is_linux32) {
        strcat(source, softfloat);
        strcat(source, linux32);
    }
    if (program->native_stdio || program->native_text) {
        strcat(source, stdio);
    }
    if (program->native_text) {
        strcat(source, text);
    }
    if (!is_linux32 && program->arm64_sync_output) {
        strcat(source, sync);
    }
    strcat(source, ")\n");
    size_t length = strlen(source);
    const char *previous = diagnostic_source_path;
    bool prev_all = load_all_embedded;
    load_all_embedded = true;
    LoadedProgram runtime = load_program("<rzc>/linux-runtime.rz", arena_copy_text(source, length), length,
                                         program->target, program->cpu, true, NULL);
    load_all_embedded = prev_all;
    if (diagnostic_count == 0) {
        check_helper_program(runtime.program, "*");
    }
    diagnostic_source_path = previous;
    if (diagnostic_count != 0) {
        fatal_error("cannot load the Linux library runtime");
    }
    return runtime.program;
}
#endif
