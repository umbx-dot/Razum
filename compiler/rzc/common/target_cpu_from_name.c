#include "common/target.h"

#include <string.h>

TargetCPU target_cpu_from_name(const char *name, size_t length) {
    static const char *const names[TARGET_CPU_COUNT] = {
        [TARGET_CPU_X64] = "x64",
        [TARGET_CPU_ARM64] = "arm64",
        [TARGET_CPU_RISCV64] = "riscv64",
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
#endif
    };
    for (int cpu = 0; cpu < TARGET_CPU_COUNT; cpu++) {
        if (names[cpu] != NULL && strlen(names[cpu]) == length && memcmp(name, names[cpu], length) == 0) {
            return (TargetCPU)cpu;
        }
    }
#ifdef RAZUM_LINUX32_ENCODER
    if (length == 13 && memcmp(name, "powerpc-440fp", 13) == 0) {
        return TARGET_CPU_POWERPC;
    }
    if (length == 4 && (memcmp(name, "i586", 4) == 0 || memcmp(name, "i686", 4) == 0)) {
        return TARGET_CPU_I386;
    }
    if (length == 6 && memcmp(name, "armv", 4) == 0 && name[4] >= '5' && name[4] <= '7' && name[5] == 'l') {
        return TARGET_CPU_ARM32;
    }
#endif
    return TARGET_CPU_COUNT;
}
