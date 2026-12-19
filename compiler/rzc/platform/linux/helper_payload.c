#include "platform/helper_payload.h"

#include <stdint.h>

extern const unsigned char razum_archive_start[];
extern const unsigned char razum_archive_end[];

#ifdef RAZUM_HAS_FOREIGN_ARCHIVE
extern const unsigned char razum_foreign_archive_start[];
extern const unsigned char razum_foreign_archive_end[];
#endif

#ifdef RAZUM_HAS_HTTPS_BACKEND
extern const unsigned char razum_https_backend_start[];
extern const unsigned char razum_https_backend_end[];
#endif

#ifdef RAZUM_HAS_CROSS_LINUX_ARCHIVE
extern const unsigned char razum_cross_linux_archive_start[];
extern const unsigned char razum_cross_linux_archive_end[];
#endif

#ifdef RAZUM_HAS_CROSS_LINUX_HTTPS
extern const unsigned char razum_cross_linux_https_start[];
extern const unsigned char razum_cross_linux_https_end[];
#endif

#ifdef RAZUM_HAS_RISCV64_ARCHIVE
extern const unsigned char razum_riscv64_archive_start[];
extern const unsigned char razum_riscv64_archive_end[];
#endif

#ifdef RAZUM_HAS_RISCV64_HTTPS
extern const unsigned char razum_riscv64_https_start[];
extern const unsigned char razum_riscv64_https_end[];
#endif

size_t archive_payload(Target target, TargetCPU cpu, const unsigned char **data) {
    if (target == TARGET_LINUX) {
        if (cpu == host_cpu()) {
            *data = razum_archive_start;
            return (uintptr_t)razum_archive_end - (uintptr_t)razum_archive_start;
        }
#ifdef RAZUM_HAS_CROSS_LINUX_ARCHIVE
        if (cpu == RAZUM_CROSS_LINUX_CPU) {
            *data = razum_cross_linux_archive_start;
            return (uintptr_t)razum_cross_linux_archive_end - (uintptr_t)razum_cross_linux_archive_start;
        }
#endif
#ifdef RAZUM_HAS_RISCV64_ARCHIVE
        if (cpu == TARGET_CPU_RISCV64) {
            *data = razum_riscv64_archive_start;
            return (uintptr_t)razum_riscv64_archive_end - (uintptr_t)razum_riscv64_archive_start;
        }
#endif
        *data = NULL;
        return 0;
    }
#ifdef RAZUM_HAS_FOREIGN_ARCHIVE
    *data = razum_foreign_archive_start;
    return (uintptr_t)razum_foreign_archive_end - (uintptr_t)razum_foreign_archive_start;
#else
    *data = NULL;
    return 0;
#endif
}

size_t https_payload(TargetCPU cpu, const unsigned char **data) {
    if (cpu != host_cpu()) {
#ifdef RAZUM_HAS_CROSS_LINUX_HTTPS
        if (cpu == RAZUM_CROSS_LINUX_CPU) {
            *data = razum_cross_linux_https_start;
            return (uintptr_t)razum_cross_linux_https_end - (uintptr_t)razum_cross_linux_https_start;
        }
#endif
#ifdef RAZUM_HAS_RISCV64_HTTPS
        if (cpu == TARGET_CPU_RISCV64) {
            *data = razum_riscv64_https_start;
            return (uintptr_t)razum_riscv64_https_end - (uintptr_t)razum_riscv64_https_start;
        }
#endif
        *data = NULL;
        return 0;
    }
#ifdef RAZUM_HAS_HTTPS_BACKEND
    *data = razum_https_backend_start;
    return (uintptr_t)razum_https_backend_end - (uintptr_t)razum_https_backend_start;
#else
    *data = NULL;
    return 0;
#endif
}
