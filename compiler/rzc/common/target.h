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
#ifdef RAZUM_LINUX32_ENCODER
    TARGET_CPU_I386,
    TARGET_CPU_ARM32,
    TARGET_CPU_MIPS,
    TARGET_CPU_MIPSEL,
    TARGET_CPU_POWERPC,
    TARGET_CPU_M68K,
    TARGET_CPU_SH4,
    TARGET_CPU_SPARC,
    TARGET_CPU_ARC700,
#endif
    TARGET_CPU_COUNT,
} TargetCPU;

#ifdef RAZUM_LINUX32_ENCODER
static inline int linux32_cpu(TargetCPU cpu) {
    return cpu >= TARGET_CPU_I386 && cpu < TARGET_CPU_COUNT;
}
#endif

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
