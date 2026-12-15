#pragma once

typedef enum {
    TARGET_WINDOWS,
    TARGET_LINUX,
} Target;

typedef enum {
    TARGET_CPU_X64,
    TARGET_CPU_ARM64,
    TARGET_CPU_RISCV64,
} TargetCPU;

Target host_target(void);

static inline TargetCPU host_cpu(void) {
#if defined(__aarch64__) || defined(_M_ARM64)
    return TARGET_CPU_ARM64;
#else
    return TARGET_CPU_X64;
#endif
}
