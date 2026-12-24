#include "driver/driver.h"

#include <stdio.h>
#include <string.h>

static const char USAGE[] =
    "usage: rzc <file.rz> [-o <file.exe>] [-S] [--asm] [--run] [--check] [--stdin] [--dll]\n"
    "  -v, -version, --version  print the compiler version\n"
    "  -o <path>  artifact to write (default: the source name with the target suffix)\n"
#ifdef RAZUM_LINUX32_ENCODER
    "  --target <target>  choose the output platform (default: the host)\n"
    "             targets: linux-x64, windows-x64, linux-arm64, linux-riscv64,\n"
    "             linux-i486, linux-i586, linux-i686, linux-armv4l, linux-armv5l,\n"
    "             linux-armv6l, linux-armv7l, linux-mips, linux-mipsel, linux-powerpc,\n"
    "             linux-powerpc-440fp, linux-m68k, linux-sh4, linux-sparc, linux-arc700\n"
#elif defined(RAZUM_RISCV64_ENCODER)
    "  --target <linux-x64|windows-x64|linux-arm64|linux-riscv64>  choose the output platform (default: the host)\n"
#elif defined(RAZUM_ARM64_ENCODER)
    "  --target <linux-x64|windows-x64|linux-arm64>  choose the output platform (default: the host)\n"
#else
    "  --target <linux-x64|windows-x64>  choose the output platform (default: the host)\n"
#endif
    "  -S         write only the .asm file next to the executable path, do not assemble\n"
    "  --asm      build the executable and keep the .asm file next to it\n"
    "  --run      run the program after building and exit with its exit code\n"
    "  --check    only report errors; write nothing\n"
    "  --dll      build a Windows DLL with optional DllMain and export declarations;\n"
    "             also writes <name>.def and <name>.h for C and C++\n"
#ifdef RAZUM_INTERNAL_ENCODER
    "  Built-in encoder enabled (Rasm, x86-64).\n"
    "  Project compile batches v1 enabled.\n"
#endif
    "  --object   build a native object file and a C ABI header\n"
    "  --shared   build a Windows DLL or Linux shared object and a C ABI header\n"
    "  --stdin    read the source text from standard input; <file.rz> still names it\n"
    "             for error messages and for finding imported modules\n"
    "  -O         optimize: keep local variables in registers (see docs/optimizer.md)\n"
    "  -march=znver3  optimize and allow Zen 3 instructions in generated code\n"
    "  -I <folder>  also look for imported modules in this folder (after the importing file's\n"
    "             folder and the main file's folder, before the built-in libraries)\n"
    "  --gui      make a window program (no console window); the same as program gui; in the source\n"
    "  --console  make a console program even if the source says program gui;\n"
    "  --symbols  print every declaration (for editors): kind, name, detail, file, line,\n"
    "             column, scope start and end line, separated by tabs; errors go to stderr\n"
    "  --source <path>  print a built-in library file, such as <rzc>/libraries/stdio/output/print_long.rz\n";

static bool usage_error(const char *message, const char *detail) {
    fprintf(stderr, "rzc: %s%s\n%s", message, detail, USAGE);
    return false;
}

bool parse_options(int argc, char **argv, Options *options) {
    *options = (Options){.target = host_target(), .cpu = host_cpu()};
    bool target_selected = false;
    for (int index = 1; index < argc; index++) {
        const char *argument = argv[index];
        if (strcmp(argument, "-o") == 0) {
            if (index + 1 >= argc) {
                return usage_error("-o needs a path", "");
            }
            options->output_path = argv[++index];
        } else if (strcmp(argument, "--target") == 0 || strncmp(argument, "--target=", 9) == 0) {
            if (target_selected) {
                return usage_error("--target may be specified once", "");
            }
            const char *target = argument[8] == '=' ? argument + 9 : index + 1 < argc ? argv[++index] : "";
            if (strcmp(target, "windows") == 0 || strcmp(target, "windows-x64") == 0) {
                options->target = TARGET_WINDOWS;
                options->cpu = TARGET_CPU_X64;
            } else if (strcmp(target, "linux") == 0) {
                options->target = TARGET_LINUX;
                options->cpu = TARGET_CPU_X64;
            } else if (strncmp(target, "linux-", 6) == 0 &&
                       (options->cpu = target_cpu_from_name(target + 6, strlen(target + 6))) != TARGET_CPU_COUNT) {
                options->target = TARGET_LINUX;
            } else {
                return usage_error("--target needs windows or linux with an optional CPU suffix, got ", target);
            }
            target_selected = true;
        } else if (strcmp(argument, "-I") == 0) {
            if (index + 1 >= argc) {
                return usage_error("-I needs a folder", "");
            }
            list_push(&import_folders, argv[++index]);
        } else if (strcmp(argument, "-O") == 0) {
            options->optimize = true;
        } else if (strcmp(argument, "-march=znver3") == 0) {
            options->optimize = true;
            options->zen3 = true;
        } else if (strcmp(argument, "-S") == 0) {
            options->asm_only = true;
        } else if (strcmp(argument, "--asm") == 0) {
            options->keep_asm = true;
        } else if (strcmp(argument, "--check") == 0) {
            options->check_only = true;
        } else if (strcmp(argument, "--stdin") == 0) {
            options->read_stdin = true;
        } else if (strcmp(argument, "--dll") == 0) {
            options->dll = true;
        } else if (strcmp(argument, "--object") == 0) {
            options->object = true;
        } else if (strcmp(argument, "--shared") == 0) {
            options->shared = true;
        } else if (strcmp(argument, "--run") == 0) {
            options->run = true;
        } else if (strcmp(argument, "--gui") == 0) {
            options->window_program = 1;
        } else if (strcmp(argument, "--console") == 0) {
            options->window_program = -1;
        } else if (strcmp(argument, "--symbols") == 0) {
            options->symbols = true;
        } else if (strcmp(argument, "--source") == 0) {
            if (index + 1 >= argc) {
                return usage_error("--source needs a library path", "");
            }
            options->show_source = argv[++index];
        } else if (strcmp(argument, "-h") == 0 || strcmp(argument, "--help") == 0) {
            fputs(USAGE, stdout);
            options->help = true;
            return true;
        } else if (argument[0] == '-') {
            return usage_error("unknown option ", argument);
        } else if (options->source_path != NULL) {
            return usage_error("only one source file is allowed, got a second one: ", argument);
        } else {
            options->source_path = argument;
        }
    }
    if (options->source_path == NULL && options->show_source == NULL) {
        return usage_error("no source file given", "");
    }
    if (options->run && (options->target != host_target() || options->cpu != host_cpu())) {
        return usage_error("--run requires the host target", "");
    }
    if (options->cpu == TARGET_CPU_ARM64) {
        if (options->target != TARGET_LINUX) {
            return usage_error("ARM64 currently targets Linux", "");
        }
        if (options->dll || options->zen3 || options->window_program > 0) {
            return usage_error("linux-arm64 requires native Linux output with default CPU tuning", "");
        }
    }
    if (options->cpu == TARGET_CPU_RISCV64) {
        if (options->target != TARGET_LINUX) {
            return usage_error("RISC-V currently targets Linux", "");
        }
        if (options->dll || options->zen3 || options->window_program > 0) {
            return usage_error("linux-riscv64 requires native Linux output with default CPU tuning", "");
        }
    }
    if (options->dll && options->run) {
        return usage_error("--run cannot run a DLL", "");
    }
    if (options->object && (options->dll || options->run || options->window_program != 0)) {
        return usage_error("--object cannot be combined with --dll, --run, --gui or --console", "");
    }
    if (options->shared && (options->dll || options->object || options->run || options->window_program != 0)) {
        return usage_error("--shared cannot be combined with --dll, --object, --run, --gui or --console", "");
    }
    return true;
}
