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

size_t archive_payload(Target target, const unsigned char **data) {
    if (target == TARGET_LINUX) {
        *data = razum_archive_start;
        return (uintptr_t)razum_archive_end - (uintptr_t)razum_archive_start;
    }
#ifdef RAZUM_HAS_FOREIGN_ARCHIVE
    *data = razum_foreign_archive_start;
    return (uintptr_t)razum_foreign_archive_end - (uintptr_t)razum_foreign_archive_start;
#else
    *data = NULL;
    return 0;
#endif
}

size_t https_payload(const unsigned char **data) {
#ifdef RAZUM_HAS_HTTPS_BACKEND
    *data = razum_https_backend_start;
    return (uintptr_t)razum_https_backend_end - (uintptr_t)razum_https_backend_start;
#else
    *data = NULL;
    return 0;
#endif
}
