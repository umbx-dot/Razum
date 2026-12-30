#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

#include "codegen/codegen.h"

const char generated_https_origin[] = "<rzc>/libraries/http/client/assembly/linux/http_https_image.asm";
const char generated_archive_origin[] = "<rzc>/libraries/archive/backend/image/assembly/archive_image.asm";

bool generated_runtime_supported(const LinkResult *link, bool linux_target, bool embedded_payloads) {
    static const char stdio[] = "<rzc>/libraries/stdio/assembly/";
    static const char program_darwin[] = "<rzc>/libraries/program/assembly/darwin/";
    static const char uefi_asm[] = "<rzc>/uefi/";
    static const char signal[] = "<rzc>/libraries/http/server/assembly/linux/signal.asm";
    static const char threads_asm[] = "<rzc>/libraries/threads/assembly/";
    static const char environment[] = "<rzc>/libraries/program/assembly/linux/environment.asm";
    static const char heap_state[] = "<rzc>/libraries/program/assembly/linux/heap_state.data.asm";
    static const char text[] = "<rzc>/libraries/text/assembly/";
    static const char math[] = "<rzc>/libraries/math/assembly/";
    const char *arguments = linux_target ? "<rzc>/libraries/program/assembly/linux/arguments.asm" :
                                          "<rzc>/libraries/program/assembly/windows/arguments.asm";
    const char *allocate = linux_target ? "<rzc>/libraries/program/assembly/linux/allocate.asm" :
                                         "<rzc>/libraries/program/assembly/windows/allocate.asm";
    const char *release = linux_target ? "<rzc>/libraries/program/assembly/linux/release.asm" :
                                        "<rzc>/libraries/program/assembly/windows/release.asm";
    if (linux_target && !embedded_payloads && link->imports.count != 0) {
        return false;
    }
    for (int index = 0; index < link->units.count; index++) {
        const AsmUnit *unit = LIST_AT(link->units, AsmUnit, index);
        AssemblyInput input = unit->original == NULL ? ASSEMBLY_INPUT_RAW : ASSEMBLY_INPUT_EXPANDED;
        if (strncmp(unit->origin, "<rzc>/", 6) != 0 && native_user_assembly_syntax(unit->text, true, input)) {
            continue;
        }
        if (embedded_payloads && (strcmp(unit->origin, generated_archive_origin) == 0 ||
                                  (linux_target && strcmp(unit->origin, generated_https_origin) == 0))) {
            continue;
        }
        if (strcmp(unit->origin, arguments) != 0 && strcmp(unit->origin, allocate) != 0 &&
            strcmp(unit->origin, release) != 0 && strcmp(unit->origin, "<rzc>/one thread") != 0 &&
            strcmp(unit->origin, "<rzc>/one thread allocator") != 0 &&
            strncmp(unit->origin, program_darwin, sizeof program_darwin - 1) != 0 &&
            strncmp(unit->origin, uefi_asm, sizeof uefi_asm - 1) != 0 &&
            strncmp(unit->origin, threads_asm, sizeof threads_asm - 1) != 0 &&
            (!linux_target || (strcmp(unit->origin, heap_state) != 0 && strcmp(unit->origin, environment) != 0 &&
                               strcmp(unit->origin, signal) != 0)) &&
            strncmp(unit->origin, stdio, sizeof stdio - 1) != 0 && strncmp(unit->origin, text, sizeof text - 1) != 0 &&
            strncmp(unit->origin, math, sizeof math - 1) != 0) {
            return false;
        }
    }
    return true;
}
#endif
