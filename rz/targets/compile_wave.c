#include "project.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/files.h"
#include "common/text_buffer.h"
#include "platform/process.h"
#include "project/batch_format.h"

typedef struct {
    const char *const *command;
    const char *receipt;
    const char *batch_path;
    int first;
    int count;
} CompileWorker;

static void put_field(TextBuffer *text, const char *value) {
    text_append_bytes(text, value, strlen(value) + 1);
}

static CompileWorker prepare_worker(const PointerList *jobs, const char *stage, int first, int count) {
    const RzCompileJob *first_job = LIST_AT(*jobs, RzCompileJob, first);
    CompileWorker worker = {.first = first, .count = count};
    if (count == 1) {
        size_t length = (size_t)first_job->arguments.count;
        const char **command = arena_alloc((length + 1) * sizeof *command);
        for (size_t index = 0; index < length; index++) {
            command[index] = LIST_AT(first_job->arguments, const char, index);
        }
        worker.command = command;
        worker.receipt = first_job->receipt;
        return worker;
    }
    TextBuffer text = {0};
    for (int index = first; index < first + count; index++) {
        const RzCompileJob *job = LIST_AT(*jobs, RzCompileJob, index);
        put_field(&text, rz_format("%d", job->arguments.count));
        put_field(&text, job->receipt == NULL ? "" : job->receipt);
        for (int argument = 0; argument < job->arguments.count; argument++) {
            put_field(&text, LIST_AT(job->arguments, const char, argument));
        }
    }
    worker.batch_path = rz_join(stage, rz_format(".compile-%d.batch", first));
    if (!write_file(worker.batch_path, text.data, text.length)) {
        rz_error("cannot write %s", worker.batch_path);
    }
    free(text.data);
    const char **command = arena_alloc(4 * sizeof *command);
    command[0] = LIST_AT(first_job->arguments, const char, 0);
    command[1] = RZ_BATCH_OPTION;
    command[2] = worker.batch_path;
    worker.command = command;
    return worker;
}

void rz_compile_wave(PointerList *jobs, const char *directory, const char *stage, int workers, bool batch) {
    if (jobs->count == 0) {
        return;
    }
    for (int index = 0; batch && index < jobs->count; index++) {
        batch = LIST_AT(*jobs, RzCompileJob, index)->arguments.count <= RZ_BATCH_ARGUMENT_LIMIT;
    }
    double started = rz_milliseconds();
    int jobs_per_worker = batch ? (jobs->count - 1) / workers + 1 : 1;
    if (jobs_per_worker > RZ_BATCH_LIMIT) {
        jobs_per_worker = RZ_BATCH_LIMIT;
    }
    int worker_count = (jobs->count - 1) / jobs_per_worker + 1;
    CompileWorker *tasks = arena_alloc((size_t)worker_count * sizeof *tasks);
    for (int index = 0; index < worker_count; index++) {
        int first = index * jobs_per_worker;
        int left = jobs->count - first;
        tasks[index] = prepare_worker(jobs, stage, first, left < jobs_per_worker ? left : jobs_per_worker);
    }
    uintptr_t running[64];
    int launched = 0;
    int reaped = 0;
    int failed = -1;
    int status = 0;
    while (reaped < launched || (failed < 0 && launched < worker_count)) {
        while (failed < 0 && launched < worker_count && launched - reaped < workers) {
            CompileWorker *worker = &tasks[launched];
            for (int index = worker->first; index < worker->first + worker->count; index++) {
                printf("Compiling %s\n", LIST_AT(*jobs, RzCompileJob, index)->name);
            }
            fflush(stdout);
            rz_build_inputs_environment(worker->receipt);
            running[launched % workers] = start_process(worker->command, directory);
            rz_build_inputs_environment(NULL);
            launched++;
        }
        int result = finish_process(running[reaped % workers]);
        if (result != 0 && failed < 0) {
            failed = reaped;
            status = result;
        }
        reaped++;
    }
    for (int index = 0; index < worker_count; index++) {
        if (tasks[index].batch_path != NULL) {
            remove(tasks[index].batch_path);
        }
    }
    if (failed >= 0) {
        const RzCompileJob *first_job = LIST_AT(*jobs, RzCompileJob, tasks[failed].first);
        rz_error("compilation starting at target '%s' exited with status %d", first_job->name, status);
    }
    printf("  %d Razum target(s) in %.1f ms\n", jobs->count, rz_milliseconds() - started);
    jobs->count = 0;
}
