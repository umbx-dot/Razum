#include "codegen/bsd/bsd.h"

#include <string.h>

#include "common/arena.h"

BsdOsSpec bsd_os_spec(Target target) {
    if (target == TARGET_OPENBSD) {
        return (BsdOsSpec){
            .osabi = 0u,
            .interp = "/usr/libexec/ld.so",
            .needed0 = "libc.so",
            .needed1 = "libpthread.so",
            .note_name = "OpenBSD",
            .note_type = 1u,
            .note_desc = 0u,
            .has_randomize = true,
        };
    }
    if (target == TARGET_NETBSD) {
        return (BsdOsSpec){
            .osabi = 2u,
            .interp = "/usr/libexec/ld.elf_so",
            .needed0 = "libc.so.12",
            .needed1 = "libpthread.so.1",
            .note_name = "NetBSD",
            .note_type = 1u,
            .note_desc = 1000000000u,
            .has_randomize = false,
        };
    }
    return (BsdOsSpec){
        .osabi = 9u,
        .interp = "/libexec/ld-elf.so.1",
        .needed0 = "libc.so.7",
        .needed1 = "libthr.so.3",
        .note_name = "FreeBSD",
        .note_type = 1u,
        .note_desc = 1400000u,
        .has_randomize = false,
    };
}

const char *bsd_map_soname(Target target, const char *dll) {
    BsdOsSpec spec = bsd_os_spec(target);
    if (dll == NULL || dll[0] == '\0' ||
        strcmp(dll, "libc") == 0 || strcmp(dll, "c") == 0 ||
        strcmp(dll, "libSystem") == 0 || strcmp(dll, "libsystem") == 0 ||
        strcmp(dll, "msvcrt") == 0) {
        return spec.needed0;
    }
    if (strcmp(dll, "libpthread") == 0 || strcmp(dll, "pthread") == 0) {
        return spec.needed1;
    }
    if (strcmp(dll, "libm") == 0 || strcmp(dll, "m") == 0) {
        return target == TARGET_FREEBSD ? "libm.so.5" : target == TARGET_NETBSD ? "libm.so.0" : "libm.so";
    }
    if (strstr(dll, ".so") != NULL) {
        return dll;
    }
    size_t len = strlen(dll);
    bool has_lib = len >= 3u && strncmp(dll, "lib", 3) == 0;
    size_t total = (has_lib ? 0u : 3u) + len + 4u;
    char *out = arena_alloc(total);
    if (has_lib) {
        memcpy(out, dll, len);
        memcpy(out + len, ".so", 4u);
    } else {
        memcpy(out, "lib", 3u);
        memcpy(out + 3u, dll, len);
        memcpy(out + 3u + len, ".so", 4u);
    }
    return out;
}

size_t bsd_collect_extra_needed(Target target, const char *const *dlls, size_t count, const char **out) {
    BsdOsSpec spec = bsd_os_spec(target);
    size_t n = 0u;
    for (size_t i = 0; i < count; i++) {
        const char *soname = bsd_map_soname(target, dlls[i]);
        if (strcmp(soname, spec.needed0) == 0 || strcmp(soname, spec.needed1) == 0) {
            continue;
        }
        bool seen = false;
        for (size_t j = 0; j < n; j++) {
            if (strcmp(out[j], soname) == 0) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            out[n++] = soname;
        }
    }
    return n;
}

const char *bsd_normalize_symbol(Target target, const char *raw) {
    if (raw == NULL || raw[0] == '\0') {
        return "";
    }
    if (strcmp(raw, "___error") == 0 || strcmp(raw, "__error") == 0 || strcmp(raw, "__errno") == 0) {
        return target == TARGET_FREEBSD ? "__error" : "__errno";
    }
    if (strcmp(raw, "_exit") == 0) {
        return "_exit";
    }
    const char *start = raw[0] == '_' ? raw + 1 : raw;
    const char *dollar = strchr(start, '$');
    size_t len = dollar != NULL ? (size_t)(dollar - start) : strlen(start);
    if (len == 18u && memcmp(start, "mach_absolute_time", 18u) == 0) {
        return "clock_gettime";
    }
    if (len == 13u && memcmp(start, "clock_gettime", 13u) == 0) {
        return "clock_gettime";
    }
    if (len == 14u && memcmp(start, "arc4random_buf", 14u) == 0) {
        return "arc4random_buf";
    }
    if (len == 4u && memcmp(start, "mmap", 4u) == 0) {
        return "mmap";
    }
    if (len == 6u && memcmp(start, "munmap", 6u) == 0) {
        return "munmap";
    }
    if (dollar == NULL) {
        return start;
    }
    char *out = arena_alloc(len + 1u);
    memcpy(out, start, len);
    out[len] = '\0';
    return out;
}

uint32_t bsd_elf_hash(const char *name) {
    uint32_t h = 0u;
    for (const unsigned char *p = (const unsigned char *)name; *p != 0u; p++) {
        h = (h << 4) + *p;
        uint32_t g = h & 0xf0000000u;
        if (g != 0u) {
            h ^= g >> 24;
        }
        h &= ~g;
    }
    return h;
}
