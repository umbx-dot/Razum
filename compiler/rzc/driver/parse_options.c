#include "driver/driver.h"

#include <stdio.h>
#include <string.h>

static const char USAGE[] =
    "rzc — Razum 0.4 optimizing compiler\n"
    "\n"
    "Usage:\n"
    "  rzc <file.rz> [options]\n"
    "\n"
    "Common options:\n"
    "  -o <path>            Output file path\n"
    "  --target <target>    Target platform (run 'rzc --targets' to list all 35)\n"
    "  -O                   Optimize code and registers\n"
    "  -march=znver3        Optimize with Zen 3 AVX2/FMA/VAES/SHA-NI\n"
    "  --run                Build and run immediately (host target)\n"
    "  --check              Type-check only; emit no output\n"
    "  --verify             Verify contracts, bounds & overflow before building\n"
    "  --test               Run inline test_* functions before building\n"
    "  -I <dir>             Add module search directory\n"
    "\n"
    "Output modes:\n"
    "  --object             Build native .o object file + C header\n"
    "  --shared / --dll     Build .so or .dll shared library + C header\n"
    "  -S / --asm           Emit assembly only / keep .asm alongside binary\n"
    "  --gui / --console    Select Windows GUI or console subsystem\n"
    "\n"
    "Tools & info:\n"
    "  doc [topic]          Quick terminal docs (tldr) for packages, symbols & recipes\n"
    "  test                 Discover and run inline test_* functions in a file\n"
    "  verify [--json]      Formally verify contracts, bounds, div-by-zero & overflow\n"
    "  --fmt [-w]           Format Razum source (use -w to edit in place)\n"
    "  --migrate-v4         Migrate a Razum 0.3 file to 0.4 syntax\n"
    "  --targets            List all supported target architectures\n"
    "  --symbols / --stdin  Editor symbol dump / read source from stdin\n"
    "  --source <path>      Print an embedded stdlib source file\n"
    "  -h, -help, --help    Show this help message\n"
    "  -v, --version        Print compiler version\n";

static const char TARGETS_LIST[] =
    "Supported Razum 0.4 targets (35 total):\n"
    "\n"
    "  Linux 64-bit:   linux-x64, linux-arm64, linux-riscv64, linux-loong64, linux-s390x\n"
    "  Linux 32-bit:   linux-i486, linux-i586, linux-i686, linux-armv4l, linux-armv5l,\n"
    "                  linux-armv6l, linux-armv7l, linux-mips, linux-mipsel, linux-powerpc,\n"
    "                  linux-powerpc-440fp, linux-m68k, linux-sh4, linux-sparc,\n"
    "                  linux-arc700, linux-riscv32, linux-loong32\n"
    "  macOS:          darwin-arm64 (aliases: macos-arm64, macos, darwin),\n"
    "                  darwin-x64 (aliases: darwin-amd64, macos-x64, macos-amd64)\n"
    "  iOS / iPadOS:   ios-arm64 (aliases: ios, ipados, iphone, ipad),\n"
    "                  ios-sim-arm64 (aliases: ios-simulator-arm64, ios-sim),\n"
    "                  ios-sim-x64 (aliases: ios-simulator-x64, ios-sim-amd64)\n"
    "  Windows:        windows-x64, windows-386, windows-arm64\n"
    "  Android:        android-arm64, android-x64, android-armv7, android-x86\n"
    "  WebAssembly:    wasip1-wasm (aliases: wasm, wasm32, wasi)\n";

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
            if (strcmp(target, "windows") == 0 || strcmp(target, "windows-x64") == 0 || strcmp(target, "windows-amd64") == 0) {
                options->target = TARGET_WINDOWS;
                options->cpu = TARGET_CPU_X64;
            } else if (strcmp(target, "windows-arm64") == 0) {
                options->target = TARGET_WINDOWS;
                options->cpu = TARGET_CPU_ARM64;
#ifdef RAZUM_LINUX32_ENCODER
            } else if (strcmp(target, "windows-386") == 0 || strcmp(target, "windows-x86") == 0 ||
                       strcmp(target, "windows-i386") == 0 || strcmp(target, "win32") == 0) {
                options->target = TARGET_WINDOWS;
                options->cpu = TARGET_CPU_I386;
#endif
            } else if (strcmp(target, "linux") == 0) {
                options->target = TARGET_LINUX;
                options->cpu = TARGET_CPU_X64;
            } else if (strncmp(target, "linux-", 6) == 0 &&
                       (options->cpu = target_cpu_from_name(target + 6, strlen(target + 6))) != TARGET_CPU_COUNT) {
                options->target = TARGET_LINUX;
            } else if (strncmp(target, "android-", 8) == 0 &&
                       (options->cpu = target_cpu_from_name(target + 8, strlen(target + 8))) != TARGET_CPU_COUNT &&
                       (options->cpu == TARGET_CPU_ARM64 || options->cpu == TARGET_CPU_X64
#ifdef RAZUM_LINUX32_ENCODER
                        || options->cpu == TARGET_CPU_ARM32 || options->cpu == TARGET_CPU_I386
#endif
                       )) {
                options->target = TARGET_ANDROID;
            } else if (strcmp(target, "darwin-arm64") == 0 || strcmp(target, "macos-arm64") == 0 ||
                       strcmp(target, "macos") == 0 || strcmp(target, "darwin") == 0) {
                options->target = TARGET_DARWIN;
                options->cpu = TARGET_CPU_ARM64;
            } else if (strcmp(target, "darwin-x64") == 0 || strcmp(target, "darwin-amd64") == 0 ||
                       strcmp(target, "macos-x64") == 0 || strcmp(target, "macos-amd64") == 0) {
                options->target = TARGET_DARWIN;
                options->cpu = TARGET_CPU_X64;
            } else if (strcmp(target, "ios-arm64") == 0 || strcmp(target, "ios") == 0 ||
                       strcmp(target, "ipados") == 0 || strcmp(target, "iphone") == 0 ||
                       strcmp(target, "ipad") == 0) {
                options->target = TARGET_IOS;
                options->cpu = TARGET_CPU_ARM64;
            } else if (strcmp(target, "ios-sim-arm64") == 0 || strcmp(target, "ios-simulator-arm64") == 0 ||
                       strcmp(target, "ios-sim") == 0) {
                options->target = TARGET_IOS_SIM;
                options->cpu = TARGET_CPU_ARM64;
            } else if (strcmp(target, "ios-sim-x64") == 0 || strcmp(target, "ios-simulator-x64") == 0 ||
                       strcmp(target, "ios-sim-amd64") == 0) {
                options->target = TARGET_IOS_SIM;
                options->cpu = TARGET_CPU_X64;
            } else if (strcmp(target, "wasip1-wasm") == 0 || strcmp(target, "wasm") == 0 ||
                       strcmp(target, "wasm32") == 0 || strcmp(target, "wasi") == 0 ||
                       strcmp(target, "wasip1/wasm") == 0) {
                options->target = TARGET_LINUX;
                options->cpu = TARGET_CPU_WASM32;
            } else {
                return usage_error("--target needs windows, linux, darwin, ios, android, or wasip1-wasm, got ", target);
            }
            target_selected = true;
        } else if (strcmp(argument, "-I") == 0) {
            if (index + 1 >= argc) {
                return usage_error("-I needs a folder", "");
            }
            list_push(&import_folders, argv[++index]);
        } else if (strcmp(argument, "-O") == 0) { options->optimize = true;
        } else if (strcmp(argument, "-march=znver3") == 0) { options->optimize = true; options->zen3 = true;
        } else if (strcmp(argument, "-S") == 0) { options->asm_only = true;
        } else if (strcmp(argument, "--asm") == 0) { options->keep_asm = true;
        } else if (strcmp(argument, "--check") == 0) { options->check_only = true;
        } else if (strcmp(argument, "--stdin") == 0) { options->read_stdin = true;
        } else if (strcmp(argument, "--dll") == 0) { options->dll = true;
        } else if (strcmp(argument, "--object") == 0) { options->object = true;
        } else if (strcmp(argument, "--shared") == 0) { options->shared = true;
        } else if (strcmp(argument, "--run") == 0) { options->run = true;
        } else if (strcmp(argument, "--gui") == 0) { options->window_program = 1;
        } else if (strcmp(argument, "--console") == 0) { options->window_program = -1;
        } else if (strcmp(argument, "--symbols") == 0) { options->symbols = true;
        } else if (strcmp(argument, "--migrate-v4") == 0 || strcmp(argument, "--convert-tov4") == 0) { options->migrate_v4 = true;
        } else if (strcmp(argument, "--fmt") == 0 || (index == 1 && strcmp(argument, "fmt") == 0)) { options->format_only = true;
        } else if (index == 1 && strcmp(argument, "verify") == 0) { options->verify_only = true;
        } else if (strcmp(argument, "--verify") == 0) { options->verify_build = true;
        } else if (index == 1 && strcmp(argument, "test") == 0) { options->test_only = true;
        } else if (strcmp(argument, "--test") == 0) { options->test_build = true;
        } else if (strcmp(argument, "--json") == 0) { options->verify_json = true;
        } else if (strcmp(argument, "-w") == 0) { options->format_write = true;
        } else if (strcmp(argument, "--source") == 0) {
            if (index + 1 >= argc) {
                return usage_error("--source needs a library path", "");
            }
            options->show_source = argv[++index];
        } else if (strcmp(argument, "--targets") == 0 || strcmp(argument, "--show-targets") == 0 ||
                   strcmp(argument, "targets") == 0) {
            fputs(TARGETS_LIST, stdout);
            options->help = true;
            return true;
        } else if (strcmp(argument, "-h") == 0 || strcmp(argument, "-help") == 0 || strcmp(argument, "--help") == 0) {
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
    if (options->cpu == TARGET_CPU_ARM64 && (is_linux_like(options->target) || is_apple_target(options->target))) {
        if (options->dll || options->zen3 || options->window_program > 0) {
            return usage_error("ARM64 native output requires default CPU tuning", "");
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
