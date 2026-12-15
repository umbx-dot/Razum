#include "common/target.h"

#include <string.h>

TargetCPU target_cpu_from_name(const char *name, size_t length) {
    static const char *const names[TARGET_CPU_COUNT] = {
        [TARGET_CPU_X64] = "x64",
        [TARGET_CPU_ARM64] = "arm64",
        [TARGET_CPU_RISCV64] = "riscv64",
    };
    for (int cpu = 0; cpu < TARGET_CPU_COUNT; cpu++) {
        if (names[cpu] != NULL && strlen(names[cpu]) == length && memcmp(name, names[cpu], length) == 0) {
            return (TargetCPU)cpu;
        }
    }
    return TARGET_CPU_COUNT;
}
