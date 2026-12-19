#pragma once

#include <stddef.h>

typedef enum {
    TARGET_WINDOWS,
    TARGET_LINUX,
} Target;

typedef enum {
    TARGET_CPU_X64,
    TARGET_CPU_ARM64,
    TARGET_CPU_RISCV64,
    TARGET_CPU_COUNT,
} TargetCPU;

Target host_target(void);
TargetCPU target_cpu_from_name(const char *name, size_t length);

static inline TargetCPU host_cpu(void) {
#if defined(__aarch64__) || defined(_M_ARM64)
    return TARGET_CPU_ARM64;
#elif defined(__riscv) && __riscv_xlen == 64
    return TARGET_CPU_RISCV64;
#else
    return TARGET_CPU_X64;
#endif
}
