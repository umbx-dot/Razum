#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    TARGET_WINDOWS,
    TARGET_LINUX,
    TARGET_ANDROID,
    TARGET_DARWIN,
    TARGET_IOS,
    TARGET_IOS_SIM,
} Target;

static inline bool is_linux_like(Target target) {
    return target == TARGET_LINUX || target == TARGET_ANDROID;
}

static inline bool is_apple_target(Target target) {
    return target == TARGET_DARWIN || target == TARGET_IOS || target == TARGET_IOS_SIM;
}

typedef enum {
    TARGET_CPU_X64,
    TARGET_CPU_ARM64,
    TARGET_CPU_RISCV64,
    TARGET_CPU_WASM32,
    TARGET_CPU_LOONG64,
    TARGET_CPU_S390X,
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
    TARGET_CPU_RISCV32,
    TARGET_CPU_LOONG32,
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
