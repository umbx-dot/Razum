#include "checking/checking.h"
#include "driver/driver.h"

#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static Program *ensure_helper_module(Program *program, Program **slot, const char *path, const char *source, const char *entry_name, const char *label) {
    if (*slot != NULL) {
        return *slot;
    }
    size_t length = strlen(source);
    int prior_errors = diagnostic_count;
    const char *previous = diagnostic_source_path;
    LoadedProgram loaded = load_program(path, arena_copy_text(source, length),
                                        length, program->target, program->cpu, true, NULL);
    if (diagnostic_count == prior_errors) {
        check_helper_program(loaded.program, entry_name);
    }
    diagnostic_source_path = previous;
    if (diagnostic_count != prior_errors) {
        fatal_error("cannot load the internal %s helpers", label);
    }
    *slot = loaded.program;
    for (int index = 0; index < loaded.units.count; index++) {
        arena_list_push(&program->helper_units, loaded.units.items[index]);
    }
    return loaded.program;
}

Function *text_helper_function(Program *program, const char *name) {
    Function *existing = find_function(program, name);
    if (existing != NULL) {
        enqueue_library_check(program, existing);
        return existing;
    }
    Program *helpers = ensure_helper_module(program, &program->text_helpers, "<rzc>/text-core.rz",
                                            "import (\n    text.internal.core\n)\n", "*", "text");
    Function *function = find_function(helpers, name);
    if (function == NULL) {
        fatal_error("missing internal text helper '%s'", name);
    }
    return function;
}

Function *panic_helper_function(Program *program, const char *name) {
    Function *existing = find_function(program, name);
    if (existing != NULL) {
        enqueue_library_check(program, existing);
        return existing;
    }
    Program *helpers = ensure_helper_module(program, &program->panic_helpers, "<rzc>/text-panic.rz",
                                            "import (\n    text.internal.panic\n)\n", "__rz_panic", "panic");
    Function *function = find_function(helpers, name);
    if (function == NULL) {
        fatal_error("missing internal panic helper '%s'", name);
    }
    return function;
}

Function *go_helper_function(Program *program, const char *name) {
    Function *existing = find_function(program, name);
    if (existing != NULL) {
        enqueue_library_check(program, existing);
        return existing;
    }
    Program *helpers = ensure_helper_module(program, &program->go_helpers, "<rzc>/threads-go.rz",
                                            "import (\n    threads.internal\n)\n", "__rz_go_spawn", "go");
    Function *function = find_function(helpers, name);
    if (function == NULL) {
        fatal_error("missing internal go helper '%s'", name);
    }
    return function;
}
