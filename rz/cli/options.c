#include "project.h"

#include <stdlib.h>
#include <string.h>

RzOptions rz_options(int argc, char **argv) {
    static const char usage[] =
        "rz -v | -version | --version\n"
        "rz build [--manifest FILE] [--target NAME] [--platform windows|linux] [--profile NAME] [--jobs N] [--offline|--locked]\n"
        "rz fetch [--manifest FILE] [--offline|--locked]\n"
        "rz add OWNER/REPO[@TAG] [--manifest FILE]\n"
        "rz update ALIAS[@TAG] [--manifest FILE]\n"
        "rz compiler-args [--target NAME] [--platform windows|linux] [--profile NAME] [--manifest FILE] [--offline|--locked]\n";
    if (argc == 1 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "help") == 0) {
        fputs(usage, stdout);
        exit(argc == 1 ? 2 : 0);
    }
    RzOptions result = {.platform = RZ_HOST};
    bool platform_selected = false;
    result.command = argv[1];
    result.profile = "dev";
    bool add = strcmp(result.command, "add") == 0;
    bool edit = add || strcmp(result.command, "update") == 0;
    bool build = strcmp(result.command, "build") == 0;
    bool flags = strcmp(result.command, "compiler-args") == 0;
    if (!edit && !build && !flags && strcmp(result.command, "fetch") != 0) {
        rz_error("unknown command '%s'; run rz --help", result.command);
    }
    for (int index = 2; index < argc; index++) {
        const char *arg = argv[index];
        if (strcmp(arg, "--offline") == 0 && !edit) {
            result.offline = true;
            result.locked = true;
        } else if (strcmp(arg, "--locked") == 0 && !edit) {
            result.locked = true;
        } else if (strcmp(arg, "--manifest") == 0 && index + 1 < argc) {
            result.manifest = argv[++index];
        } else if (build && strcmp(arg, "--jobs") == 0 && index + 1 < argc) {
            const char *value = argv[++index];
            char *end = NULL;
            long jobs = strtol(value, &end, 10);
            if (*end != '\0' || jobs < 1 || jobs > 64) {
                rz_error("--jobs needs an integer from 1 to 64");
            }
            result.jobs = (int)jobs;
        } else if ((build || flags) && strcmp(arg, "--profile") == 0 && index + 1 < argc) {
            result.profile = argv[++index];
        } else if ((build || flags) && strcmp(arg, "--target") == 0 && index + 1 < argc) {
            result.target = argv[++index];
        } else if ((build || flags) && strcmp(arg, "--platform") == 0 && index + 1 < argc) {
            if (platform_selected) {
                rz_error("--platform may be specified once");
            }
            const char *platform = argv[++index];
            result.platform = strcmp(platform, "windows") == 0 ? RZ_WINDOWS : strcmp(platform, "linux") == 0 ? RZ_LINUX : 0;
            if (result.platform == 0) {
                rz_error("--platform needs windows or linux, got '%s'", platform);
            }
            platform_selected = true;
        } else if (edit && result.package == NULL && arg[0] != '-') {
            result.package = arg;
        } else {
            rz_error("unexpected argument '%s'; run rz --help", arg);
        }
    }
    if (!rz_name(result.profile) || (result.target != NULL && !rz_name(result.target))) {
        rz_error("invalid profile or target name");
    }
    if (edit && result.package == NULL) {
        rz_error("specify %s", add ? "OWNER/REPO[@TAG]" : "ALIAS[@TAG]");
    }
    return result;
}
