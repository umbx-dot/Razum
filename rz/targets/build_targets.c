#include "project.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/files.h"
#include "platform/filesystem.h"
#include "platform/process.h"

static const char *unfinished_stage;
static PointerList unfinished_files;

static void remove_stage(void) {
    if (unfinished_stage == NULL) {
        return;
    }
    for (int index = 0; index < unfinished_files.count; index++) {
        remove(rz_join(unfinished_stage, LIST_AT(unfinished_files, const char, index)));
    }
    PointerList assembly = {0};
    list_files(unfinished_stage, ".asm", false, &assembly);
    for (int index = 0; index < assembly.count; index++) {
        remove(LIST_AT(assembly, const char, index));
    }
    rz_remove_directory(unfinished_stage);
}

static void compile_target(const RzProject *project, const RzTarget *target, const char *compiler,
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
    rz_run(arguments, project->root);
}

static void add_output(PointerList *outputs, const char *entry) {
    for (int index = 0; index < outputs->count; index++) {
        const char *prior = LIST_AT(*outputs, const char, index);
#ifdef _WIN32
        bool equal = _stricmp(prior, entry) == 0;
#else
        bool equal = strcmp(prior, entry) == 0;
#endif
        if (equal) {
            rz_error("multiple targets write %s", entry);
        }
    }
    rz_add_argument(outputs, entry);
}

static PointerList target_outputs(const RzProject *project, const RzTarget *target) {
    PointerList outputs = {0};
    rz_add_argument(&outputs, rz_target_filename(target, project->platform));
    if (target->kind != RZ_CMAKE) {
        PointerList flags = {0};
        rz_compiler_args(project, target, &flags);
        for (int flag = 0; flag < flags.count; flag++) {
            if (strcmp(LIST_AT(flags, const char, flag), "--asm") == 0) {
                rz_add_argument(&outputs, rz_format("%s.asm", target->name));
            }
        }
    }
    if (target->kind == RZ_DLL || target->kind == RZ_OBJECT || target->kind == RZ_SHARED) {
        rz_add_argument(&outputs, rz_format("%s.h", target->name));
    }
    if (target->kind == RZ_DLL || (target->kind == RZ_SHARED && project->platform == RZ_WINDOWS)) {
        rz_add_argument(&outputs, rz_format("%s.def", target->name));
    }
    return outputs;
}

typedef struct {
    RzTarget *target;
    PointerList files;
    const char *stamp;
} BuildTarget;

static bool matches_stamp(const char *stamp, const char *kind, const char *fingerprint, const RzTarget *target) {
    return fingerprint != NULL && stamp != NULL && strcmp(stamp, rz_format("%s%s %s", kind, fingerprint, target->name)) == 0;
}

static bool outputs_exist(const char *output, PointerList paths) {
    for (int index = 0; index < paths.count; index++) {
        if (path_kind(rz_join(output, LIST_AT(paths, const char, index))) != PATH_FILE) {
            return false;
        }
    }
    return true;
}

static bool prerequisite_dirty(const RzProject *project, const RzTarget *target) {
    for (int index = 0; index < target->needs.count; index++) {
        const char *name = LIST_AT(target->needs, const char, index);
        if (rz_find_target(project, name)->dirty) {
            return true;
        }
    }
    return false;
}

void rz_build(const RzProject *project, const RzOptions *options, PointerList imports) {
    double started = rz_milliseconds();
    PointerList order = rz_build_order(project, options->target);
    BuildTarget *targets = arena_alloc((size_t)order.count * sizeof *targets);
    PointerList outputs = {0};
    const char *compiler = rz_tool("rzc", "RZC");
    bool native = false;
    for (int index = 0; index < order.count; index++) {
        RzTarget *target = LIST_AT(order, RzTarget, index);
        RzKind kind = target->kind;
        PathKind source = path_kind(rz_join(project->root, target->source));
        if (source != (kind == RZ_CMAKE ? PATH_DIRECTORY : PATH_FILE)) {
            rz_error("target '%s': source not found: %s", target->name, target->source);
        }
        BuildTarget *build = &targets[index];
        build->target = target;
        build->stamp = rz_format(".target-%s", target->name);
        build->files = target_outputs(project, target);
        for (int file = 0; file < build->files.count; file++) {
            add_output(&outputs, LIST_AT(build->files, const char, file));
        }
        native |= kind == RZ_CMAKE;
    }
    const char *output = rz_join(project->root, rz_format("build/%s/%s", rz_platform(project->platform), options->profile));
    rz_make_directories(output);
    uintptr_t lock = rz_lock_file(rz_join(output, ".build-lock"));
    if (lock == 0) {
        rz_error("cannot lock %s; another process may be building this profile", output);
    }
    const char *common = native ? NULL : rz_common_fingerprint(project, options, compiler, imports);
    const char *wide = NULL;
    bool scanned = false;
    bool any_dirty = false;
    RzInputCache input_cache = {0};
    for (int index = 0; index < order.count; index++) {
        BuildTarget *build = &targets[index];
        RzTarget *target = build->target;
        bool current = false;
        if (common != NULL && !prerequisite_dirty(project, target) && outputs_exist(output, build->files)) {
            size_t prior_size = 0;
            char *prior = read_file(rz_join(output, build->stamp), &prior_size);
            if (prior != NULL && prior[0] == 'P') {
                char *receipt = strchr(prior, '\n');
                if (receipt != NULL && target->needs.count == 0) {
                    *receipt++ = '\0';
                    current = matches_stamp(prior, "P", common, target) && rz_inputs_match(&input_cache, receipt);
                }
            } else if (prior != NULL && prior[0] == 'B') {
                if (!scanned) {
                    wide = rz_build_fingerprint(project, common, imports);
                    scanned = true;
                }
                current = matches_stamp(prior, "B", wide, target);
            }
        }
        target->dirty = !current;
        any_dirty |= target->dirty;
    }
    if (!any_dirty) {
        printf("Up to date (%s, %.1f ms)\n", options->profile, rz_milliseconds() - started);
        rz_unlock_file(lock);
        return;
    }
    if (!native && !scanned) {
        wide = rz_build_fingerprint(project, common, imports);
    }
    const char *stage = rz_temporary_directory(output, "build");
    unfinished_stage = stage;
    atexit(remove_stage);
    rz_build_inputs_environment(NULL);
    PointerList published = {0};
    for (int index = 0; index < order.count; index++) {
        BuildTarget *build = &targets[index];
        const RzTarget *target = build->target;
        if (!target->dirty) {
            continue;
        }
        for (int file = 0; file < build->files.count; file++) {
            const char *name = LIST_AT(build->files, const char, file);
            rz_add_argument(&published, name);
            rz_add_argument(&unfinished_files, name);
        }
        const char *receipt = NULL;
        if (!native && common != NULL && target->needs.count == 0) {
            const char *name = rz_format(".inputs-%s", target->name);
            receipt = rz_join(stage, name);
            rz_add_argument(&unfinished_files, name);
        }
        double before = rz_milliseconds();
        printf("%s %s\n", target->kind == RZ_CMAKE ? "Building with CMake" : "Compiling", target->name);
        fflush(stdout);
        if (target->kind == RZ_CMAKE) {
            rz_build_cmake(project, target, options, stage);
        } else {
            rz_build_inputs_environment(receipt);
            compile_target(project, target, compiler, stage, imports);
            rz_build_inputs_environment(NULL);
        }
        printf("  %.1f ms\n", rz_milliseconds() - before);
        if (target->kind != RZ_CMAKE) {
            size_t receipt_size = 0;
            const char *data = receipt == NULL ? NULL : read_file(receipt, &receipt_size);
            const char *stamp = data != NULL && receipt_size > 0 && data[0] == 'F' ? rz_format("P%s %s\n%s", common, target->name, data)
                              : wide != NULL ? rz_format("B%s %s", wide, target->name) : "";
            rz_add_argument(&unfinished_files, build->stamp);
            if (!write_file(rz_join(stage, build->stamp), stamp, strlen(stamp))) {
                rz_error("cannot stage the build stamp for '%s'", target->name);
            }
            rz_add_argument(&published, build->stamp);
        }
    }
    rz_publish_outputs(stage, output, published);
    printf("Built %s in %.1f ms\n", output, rz_milliseconds() - started);
    rz_unlock_file(lock);
}
