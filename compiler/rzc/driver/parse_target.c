#include "driver/driver.h"

#include <stdio.h>
#include <string.h>

static const char TARGETS_LIST[] =
    "Supported Razum 0.4 targets (60 total):\n"
    "\n"
    "  Linux 64-bit:   linux-x64, linux-arm64, linux-riscv64, linux-loong64, linux-s390x,\n"
    "                  linux-ppc64, linux-ppc64le, linux-mips64, linux-mips64le, linux-sparc64\n"
    "  Linux 32-bit:   linux-i486, linux-i586, linux-i686, linux-armv4l, linux-armv5l,\n"
    "                  linux-armv6l, linux-armv7l, linux-armv7hf (VFPv3/NEON), linux-mips,\n"
    "                  linux-mipsel, linux-powerpc, linux-powerpc-440fp, linux-m68k,\n"
    "                  linux-sh4, linux-sparc, linux-arc700, linux-riscv32, linux-loong32\n"
    "  macOS:          darwin-arm64, darwin-x64\n"
    "  iOS / iPadOS:   ios-arm64, ios-sim-arm64, ios-sim-x64\n"
    "  tvOS:           tvos-arm64, tvos-sim-arm64, tvos-sim-x64\n"
    "  watchOS:        watchos-arm64, watchos-sim-arm64, watchos-sim-x64\n"
    "  visionOS:       visionos-arm64, visionos-sim-arm64\n"
    "  BSD:            freebsd-x64, freebsd-arm64, freebsd-riscv64,\n"
    "                  openbsd-x64, openbsd-arm64, netbsd-x64, netbsd-arm64\n"
    "  UEFI:           uefi-x64, uefi-arm64\n"
    "  Windows:        windows-x64, windows-386, windows-arm64\n"
    "  Android:        android-arm64, android-x64, android-armv7, android-x86\n"
    "  WebAssembly:    wasip1-wasm, wasip2-wasm (Component Model + wasi:sockets), wasm64\n";

void print_supported_targets(void) {
    fputs(TARGETS_LIST, stdout);
}

static bool match_any(const char *s, const char *a, const char *b, const char *c, const char *d) {
    return strcmp(s, a) == 0 || (b != NULL && strcmp(s, b) == 0) ||
           (c != NULL && strcmp(s, c) == 0) || (d != NULL && strcmp(s, d) == 0);
}

bool parse_target_name(const char *target, Target *out_target, TargetCPU *out_cpu) {
    if (match_any(target, "windows", "windows-x64", "windows-amd64", NULL)) {
        *out_target = TARGET_WINDOWS; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (match_any(target, "windows-arm64", "windows-aarch64", NULL, NULL)) {
        *out_target = TARGET_WINDOWS; *out_cpu = TARGET_CPU_ARM64; return true;
    }
#ifdef RAZUM_LINUX32_ENCODER
    if (match_any(target, "windows-386", "windows-x86", "windows-i386", "win32")) {
        *out_target = TARGET_WINDOWS; *out_cpu = TARGET_CPU_I386; return true;
    }
#endif
    if (strcmp(target, "linux") == 0) {
        *out_target = TARGET_LINUX; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (strncmp(target, "linux-", 6) == 0) {
        TargetCPU cpu = target_cpu_from_name(target + 6, strlen(target + 6));
        if (cpu != TARGET_CPU_COUNT && !is_wasm_cpu(cpu)) {
            *out_target = TARGET_LINUX; *out_cpu = cpu; return true;
        }
        return false;
    }
    if (strncmp(target, "android-", 8) == 0) {
        TargetCPU cpu = target_cpu_from_name(target + 8, strlen(target + 8));
        if (cpu == TARGET_CPU_ARM64 || cpu == TARGET_CPU_X64
#ifdef RAZUM_LINUX32_ENCODER
            || cpu == TARGET_CPU_ARM32 || cpu == TARGET_CPU_I386
#endif
        ) {
            *out_target = TARGET_ANDROID; *out_cpu = cpu; return true;
        }
        return false;
    }
    if (match_any(target, "darwin-arm64", "macos-arm64", "macos", "darwin")) {
        *out_target = TARGET_DARWIN; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "darwin-x64", "darwin-amd64", "macos-x64", "macos-amd64")) {
        *out_target = TARGET_DARWIN; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (match_any(target, "ios-arm64", "ios", "ipados", "iphone") || strcmp(target, "ipad") == 0) {
        *out_target = TARGET_IOS; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "ios-sim-arm64", "ios-simulator-arm64", "ios-sim", NULL)) {
        *out_target = TARGET_IOS_SIM; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "ios-sim-x64", "ios-simulator-x64", "ios-sim-amd64", NULL)) {
        *out_target = TARGET_IOS_SIM; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (match_any(target, "tvos-arm64", "tvos", "appletv", NULL)) {
        *out_target = TARGET_TVOS; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "tvos-sim-arm64", "tvos-simulator-arm64", "tvos-sim", NULL)) {
        *out_target = TARGET_TVOS_SIM; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "tvos-sim-x64", "tvos-simulator-x64", "tvos-sim-amd64", NULL)) {
        *out_target = TARGET_TVOS_SIM; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (match_any(target, "watchos-arm64", "watchos", "applewatch", NULL)) {
        *out_target = TARGET_WATCHOS; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "watchos-sim-arm64", "watchos-simulator-arm64", "watchos-sim", NULL)) {
        *out_target = TARGET_WATCHOS_SIM; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "watchos-sim-x64", "watchos-simulator-x64", "watchos-sim-amd64", NULL)) {
        *out_target = TARGET_WATCHOS_SIM; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (match_any(target, "visionos-arm64", "visionos", "xros", "visionpro")) {
        *out_target = TARGET_VISIONOS; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "visionos-sim-arm64", "visionos-simulator-arm64", "visionos-sim", "xros-sim")) {
        *out_target = TARGET_VISIONOS_SIM; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "freebsd-x64", "freebsd-amd64", "freebsd", NULL)) {
        *out_target = TARGET_FREEBSD; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (match_any(target, "freebsd-arm64", "freebsd-aarch64", NULL, NULL)) {
        *out_target = TARGET_FREEBSD; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (strcmp(target, "freebsd-riscv64") == 0) {
        *out_target = TARGET_FREEBSD; *out_cpu = TARGET_CPU_RISCV64; return true;
    }
    if (match_any(target, "openbsd-x64", "openbsd-amd64", "openbsd", NULL)) {
        *out_target = TARGET_OPENBSD; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (match_any(target, "openbsd-arm64", "openbsd-aarch64", NULL, NULL)) {
        *out_target = TARGET_OPENBSD; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "netbsd-x64", "netbsd-amd64", "netbsd", NULL)) {
        *out_target = TARGET_NETBSD; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (match_any(target, "netbsd-arm64", "netbsd-aarch64", NULL, NULL)) {
        *out_target = TARGET_NETBSD; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "uefi-x64", "uefi-amd64", "uefi", "efi-x64")) {
        *out_target = TARGET_UEFI; *out_cpu = TARGET_CPU_X64; return true;
    }
    if (match_any(target, "uefi-arm64", "uefi-aarch64", "efi-arm64", NULL)) {
        *out_target = TARGET_UEFI; *out_cpu = TARGET_CPU_ARM64; return true;
    }
    if (match_any(target, "wasip1-wasm", "wasm", "wasm32", "wasi") || strcmp(target, "wasip1/wasm") == 0) {
        *out_target = TARGET_LINUX; *out_cpu = TARGET_CPU_WASM32; return true;
    }
    if (match_any(target, "wasip2-wasm", "wasip2", "wasi-p2", "wasip2/wasm")) {
        *out_target = TARGET_WASIP2; *out_cpu = TARGET_CPU_WASM32; return true;
    }
    if (match_any(target, "wasm64", "wasip1-wasm64", "memory64", "wasm64-wasi")) {
        *out_target = TARGET_LINUX; *out_cpu = TARGET_CPU_WASM64; return true;
    }
    return false;
}
