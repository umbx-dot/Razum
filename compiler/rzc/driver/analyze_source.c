#include "driver/driver.h"

#include "checking/checking.h"
#include "common/diagnostics.h"

typedef struct {
    LoadedProgram *loaded;
} AnalyzeWork;

static void check_work(void *data) {
    AnalyzeWork *work = data;
    check_program(work->loaded->program, false);
}

LoadedProgram analyze_source(const char *source_path, const char *text, size_t length, Target target, TargetCPU cpu) {
    bool prev = load_all_embedded;
    load_all_embedded = true;
    LoadedProgram loaded = load_program(source_path, text, length, target, cpu, true, NULL);
    load_all_embedded = prev;
    AnalyzeWork work = {&loaded};
    diagnostic_try(check_work, &work);
    return loaded;
}
