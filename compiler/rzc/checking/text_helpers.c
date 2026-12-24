#include "checking/checking.h"
#include "driver/driver.h"

#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static Program *ensure_text_helpers(Program *program) {
    if (program->text_helpers != NULL) {
        return program->text_helpers;
    }
    static const char source[] = "import text.internal.core\n";
    const char *previous = diagnostic_source_path;
    LoadedProgram loaded = load_program("<rzc>/text-core.rz", arena_copy_text(source, sizeof source - 1),
                                        sizeof source - 1, program->target, program->cpu, true, NULL);
    if (diagnostic_count == 0) {
        check_program(loaded.program, false);
    }
    diagnostic_source_path = previous;
    if (diagnostic_count != 0) {
        fatal_error("cannot load the internal text helpers");
    }
    program->text_helpers = loaded.program;
    return loaded.program;
}

Function *text_helper_function(Program *program, const char *name) {
    Program *helpers = ensure_text_helpers(program);
    Function *function = find_function(helpers, name);
    if (function == NULL) {
        fatal_error("missing internal text helper '%s'", name);
    }
    return function;
}
