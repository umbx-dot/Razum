#include "targets/build_target.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/files.h"
#include "platform/filesystem.h"
#include "platform/process.h"

static PointerList compile_arguments(const RzProject *project, const RzTarget *target, const char *compiler,
                           const char *stage, PointerList imports) {
    PointerList arguments = {0};
    rz_add_argument(&arguments, compiler);
    rz_add_argument(&arguments, rz_join(project->root, target->source));
    rz_add_argument(&arguments, "-o");
    rz_add_argument(&arguments, rz_join(stage, rz_target_filename(target, project->platform)));
    if (target->kind == RZ_DLL || target->kind == RZ_OBJECT || target->kind == RZ_SHARED) {
        const char *mode = target->kind == RZ_DLL ? "--dll" : target->kind == RZ_OBJECT ? "--object" : "--shared";
        rz_add_argument(&arguments, mode);
    }
    rz_compiler_args(project, target, &arguments);
    for (int index = 0; index < imports.count; index++) {
        rz_add_argument(&arguments, "-I");
        rz_add_argument(&arguments, LIST_AT(imports, const char, index));
    }
    return arguments;
}

static int build_wave(const RzProject *project, const RzTarget *target) {
    int wave = 0;
    for (int index = 0; index < target->needs.count; index++) {
        const RzTarget *prerequisite = rz_find_target(project, LIST_AT(target->needs, const char, index));
        if (prerequisite->dirty && prerequisite->build_wave >= wave) {
            wave = prerequisite->build_wave + 1;
        }
    }
    return wave;
}

static bool supports_batches(const RzProject *project, const char *compiler, const char *stage) {
    const char *help_path = rz_join(stage, ".compiler-help.batch");
    const char *command[] = {compiler, "--help", NULL};
    size_t length = 0;
    const char *help = run_process_output(command, project->root, help_path) == 0 ? read_file(help_path, &length) : NULL;
    remove(help_path);
    return help != NULL && strstr(help, "Project compile batches v1 enabled.") != NULL;
}

void rz_compile_targets(const RzProject *project, const RzOptions *options, const char *stage,
                        const char *compiler, PointerList imports, BuildTarget *targets, int count) {
    PointerList *waves = arena_alloc((size_t)count * sizeof *waves);
    int wave_count = 0;
    for (int index = 0; index < count; index++) {
        RzTarget *target = targets[index].target;
        if (!target->dirty) {
            continue;
        }
        int wave = build_wave(project, target);
        target->build_wave = wave;
        list_push(&waves[wave], &targets[index]);
        if (wave >= wave_count) {
            wave_count = wave + 1;
        }
    }
    int workers = options->jobs;
    if (workers == 0) {
        int cores = process_worker_count();
        workers = cores < 8 ? cores : 8;
    }
    const char *sibling = rz_sibling(rz_format("rzc%s", rz_exe_suffix(RZ_HOST)));
    bool bundled = sibling != NULL && same_file(compiler, sibling);
    bool probed = false;
    bool batch = false;
    PointerList jobs = {0};
    for (int wave = 0; wave < wave_count; wave++) {
        const PointerList *ready = &waves[wave];
        for (int index = 0; index < ready->count; index++) {
            const BuildTarget *build = LIST_AT(*ready, BuildTarget, index);
            const RzTarget *target = build->target;
            if (target->kind != RZ_CMAKE) {
                RzCompileJob *job = arena_alloc(sizeof *job);
                *job = (RzCompileJob){.name = target->name, .receipt = build->receipt,
                                     .arguments = compile_arguments(project, target, compiler, stage, imports)};
                list_push(&jobs, job);
            }
        }
        if (bundled && !probed && jobs.count > workers) {
            batch = supports_batches(project, compiler, stage);
            probed = true;
        }
        rz_compile_wave(&jobs, project->root, stage, workers, batch);
        for (int index = 0; index < ready->count; index++) {
            const RzTarget *target = LIST_AT(*ready, BuildTarget, index)->target;
            if (target->kind == RZ_CMAKE) {
                double before = rz_milliseconds();
                printf("Building with CMake %s\n", target->name);
                fflush(stdout);
                rz_build_cmake(project, target, options, stage);
                printf("  %.1f ms\n", rz_milliseconds() - before);
            }
        }
    }
    for (int wave = 0; wave < wave_count; wave++) {
        free(waves[wave].items);
    }
    free(jobs.items);
}
