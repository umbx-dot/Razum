#include "common/target.h"

#include <string.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

TargetCPU target_cpu_from_name(const char *name, size_t length) {
#ifdef RAZUM_NATIVE_FRONTEND
#ifdef RAZUM_LINUX32_ENCODER
    return (TargetCPU)rzc_target_cpu_from_name((uint8_t *)(uintptr_t)name, (int64_t)length, 1);
#else
    return (TargetCPU)rzc_target_cpu_from_name((uint8_t *)(uintptr_t)name, (int64_t)length, 0);
#endif
#else
    static const char *const names[TARGET_CPU_COUNT] = {
        [TARGET_CPU_X64] = "x64",
        [TARGET_CPU_ARM64] = "arm64",
        [TARGET_CPU_RISCV64] = "riscv64",
        [TARGET_CPU_WASM32] = "wasm32",
        [TARGET_CPU_WASM64] = "wasm64",
        [TARGET_CPU_LOONG64] = "loong64",
        [TARGET_CPU_S390X] = "s390x",
        [TARGET_CPU_PPC64] = "ppc64",
        [TARGET_CPU_PPC64LE] = "ppc64le",
        [TARGET_CPU_MIPS64] = "mips64",
        [TARGET_CPU_MIPS64LE] = "mips64le",
        [TARGET_CPU_SPARC64] = "sparc64",
#ifdef RAZUM_LINUX32_ENCODER
        [TARGET_CPU_I386] = "i486",
        [TARGET_CPU_ARM32] = "armv4l",
        [TARGET_CPU_MIPS] = "mips",
        [TARGET_CPU_MIPSEL] = "mipsel",
        [TARGET_CPU_POWERPC] = "powerpc",
        [TARGET_CPU_M68K] = "m68k",
        [TARGET_CPU_SH4] = "sh4",
        [TARGET_CPU_SPARC] = "sparc",
        [TARGET_CPU_ARC700] = "arc700",
        [TARGET_CPU_RISCV32] = "riscv32",
        [TARGET_CPU_LOONG32] = "loong32",
        [TARGET_CPU_ARM32HF] = "armv7hf",
#endif
    };
    for (int cpu = 0; cpu < TARGET_CPU_COUNT; cpu++) {
        if (names[cpu] != NULL && strlen(names[cpu]) == length && memcmp(name, names[cpu], length) == 0) {
            return (TargetCPU)cpu;
        }
    }
    if (length == 5 && memcmp(name, "amd64", 5) == 0) {
        return TARGET_CPU_X64;
    }
    if (length == 7 && memcmp(name, "aarch64", 7) == 0) {
        return TARGET_CPU_ARM64;
    }
    if (length == 11 && memcmp(name, "loongarch64", 11) == 0) {
        return TARGET_CPU_LOONG64;
    }
    if (length == 9 && memcmp(name, "powerpc64", 9) == 0) {
        return TARGET_CPU_PPC64;
    }
    if (length == 11 && memcmp(name, "powerpc64le", 11) == 0) {
        return TARGET_CPU_PPC64LE;
    }
#ifdef RAZUM_LINUX32_ENCODER
    if (length == 11 && memcmp(name, "loongarch32", 11) == 0) {
        return TARGET_CPU_LOONG32;
    }
    if (length == 13 && memcmp(name, "powerpc-440fp", 13) == 0) {
        return TARGET_CPU_POWERPC;
    }
    if ((length == 5 && memcmp(name, "armhf", 5) == 0) ||
        (length == 11 && memcmp(name, "armv7eabihf", 11) == 0)) {
        return TARGET_CPU_ARM32HF;
    }
    if ((length == 4 && (memcmp(name, "i586", 4) == 0 || memcmp(name, "i686", 4) == 0 || memcmp(name, "i386", 4) == 0)) ||
        (length == 3 && (memcmp(name, "386", 3) == 0 || memcmp(name, "x86", 3) == 0))) {
        return TARGET_CPU_I386;
    }
    if ((length == 6 && memcmp(name, "armv", 4) == 0 && name[4] >= '5' && name[4] <= '7' && name[5] == 'l') ||
        (length == 5 && memcmp(name, "armv7", 5) == 0) ||
        (length == 3 && memcmp(name, "arm", 3) == 0)) {
        return TARGET_CPU_ARM32;
    }
#endif
    return TARGET_CPU_COUNT;
#endif
}
