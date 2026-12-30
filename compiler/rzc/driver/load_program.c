#include "driver/driver.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/files.h"
#include "common/suggest.h"
#include "common/text_buffer.h"
#include "embedded/embedded_files.h"
#include "lexing/lexing.h"
#include "linking/linking.h"
#include "parsing/parsing.h"
#include "platform/filesystem.h"

static const char EMBEDDED_PREFIX[] = "<rzc>/libraries/";

typedef struct {
    Program *program;
    PointerList loaded;
    PointerList *units;
    PointerList folders;
    TextBuffer *inputs;
    const char **loaded_buckets;
    int loaded_capacity;
    IdentSet idents;
    int *lazy_indices;
    int lazy_count;
    int lazy_capacity;
    uint8_t *lazy_state;
} Loader;

PointerList import_folders = {0};
bool load_all_embedded = false;

static char *joined(const char *first, const char *second, const char *third) {
    size_t size = strlen(first) + strlen(second) + strlen(third) + 1;
    char *result = arena_alloc(size);
    snprintf(result, size, "%s%s%s", first, second, third);
    return result;
}

static char *directory_of(const char *path) {
    const char *slash = NULL;
    for (const char *cursor = path; *cursor != '\0'; cursor++) {
        if (*cursor == '/' || *cursor == '\\') {
            slash = cursor;
        }
    }
    return slash == NULL ? arena_copy_text("", 0) : arena_copy_text(path, (size_t)(slash - path + 1));
}

static const char *without_dot_slash(const char *path) {
    return (path[0] == '.' && (path[1] == '/' || path[1] == '\\')) ? path + 2 : path;
}

#ifdef _WIN32
static char path_character(char character) {
    if (character == '\\') {
        return '/';
    }
    return character >= 'A' && character <= 'Z' ? (char)(character + 'a' - 'A') : character;
}
#endif

static bool same_path(const char *left, const char *right) {
    left = without_dot_slash(left);
    right = without_dot_slash(right);
#ifndef _WIN32
    return strcmp(left, right) == 0;
#else
    for (; *left != '\0' && *right != '\0'; left++, right++) {
        if (*left != *right && path_character(*left) != path_character(*right)) {
            return false;
        }
    }
    return *left == *right;
#endif
}

static uint32_t hash_path(const char *path) {
    path = without_dot_slash(path);
    uint32_t hash = 2166136261u;
    for (const unsigned char *cursor = (const unsigned char *)path; *cursor != '\0'; cursor++) {
        unsigned char c = *cursor;
#ifdef _WIN32
        c = (unsigned char)path_character((char)c);
#endif
        hash = (hash ^ c) * 16777619u;
    }
    return hash;
}

static bool was_loaded(const Loader *loader, const char *key) {
    if (loader->loaded_capacity == 0) {
        return false;
    }
    uint32_t mask = (uint32_t)(loader->loaded_capacity - 1);
    uint32_t slot = hash_path(key) & mask;
    while (loader->loaded_buckets[slot] != NULL) {
        if (same_path(loader->loaded_buckets[slot], key)) {
            return true;
        }
        slot = (slot + 1) & mask;
    }
    return false;
}

static void insert_loaded_key(Loader *loader, const char *key) {
    if (loader->loaded_capacity == 0 || loader->loaded.count * 2 >= loader->loaded_capacity) {
        int next = loader->loaded_capacity == 0 ? 128 : loader->loaded_capacity * 2;
        const char **buckets = arena_alloc((size_t)next * sizeof *buckets);
        memset(buckets, 0, (size_t)next * sizeof *buckets);
        uint32_t mask = (uint32_t)(next - 1);
        for (int i = 0; i < loader->loaded.count; i++) {
            const char *existing = LIST_AT(loader->loaded, const char, i);
            uint32_t slot = hash_path(existing) & mask;
            while (buckets[slot] != NULL) {
                slot = (slot + 1) & mask;
            }
            buckets[slot] = existing;
        }
        loader->loaded_buckets = buckets;
        loader->loaded_capacity = next;
    }
    uint32_t mask = (uint32_t)(loader->loaded_capacity - 1);
    uint32_t slot = hash_path(key) & mask;
    while (loader->loaded_buckets[slot] != NULL) {
        slot = (slot + 1) & mask;
    }
    loader->loaded_buckets[slot] = key;
}

static bool is_loaded(Loader *loader, const char *key) {
    if (was_loaded(loader, key)) {
        return true;
    }
    insert_loaded_key(loader, key);
    arena_list_push(&loader->loaded, (void *)key);
    return false;
}

static void parse_template(Loader *loader, const char *path, const char *text, bool integers_only) {
    TextBuffer output = {0};
    for (int index = 0; index < TEMPLATE_TYPE_COUNT; index++) {
        if (!integers_only || TEMPLATE_TYPES[index].is_integer) {
            char *instance = instantiate_template(text, &TEMPLATE_TYPES[index], &output);
            parse_file(tokenize_module(instance, output.length), loader->program, path, instance, true);
        }
    }
    free(output.data);
}

typedef enum {
    NOT_A_TEMPLATE,
    TEMPLATE_FOR_EVERY_NUMBER,
    TEMPLATE_FOR_INTEGERS,
} TemplateSet;

static TemplateSet template_set(const char *path) {
    char *normalized = arena_copy_text(path, strlen(path));
    for (char *cursor = normalized; *cursor != '\0'; cursor++) {
        *cursor = *cursor == '\\' ? '/' : *cursor;
    }
    if (strstr(normalized, "libraries/array/each/") != NULL) {
        return TEMPLATE_FOR_EVERY_NUMBER;
    }
    return strstr(normalized, "libraries/array/integers/") != NULL ? TEMPLATE_FOR_INTEGERS : NOT_A_TEMPLATE;
}

static void parse_source(Loader *loader, const char *path, const char *text, size_t length, bool is_library) {
    if (is_loaded(loader, path)) {
        return;
    }
    if (!is_library || strncmp(path, "<rzc>/libraries/stdio/", 22) != 0 ||
        strncmp(path, "<rzc>/libraries/stdio/internal/", 31) == 0) {
        ident_set_scan(&loader->idents, text, length);
    }
    diagnostic_source_path = path;
    register_diagnostic_source(path, text);
    TemplateSet set = template_set(path);
    if (set == NOT_A_TEMPLATE) {
        parse_file(is_library ? tokenize_module(text, length) : tokenize(text, length), loader->program, path, text, is_library);
    } else {
        parse_template(loader, path, text, set == TEMPLATE_FOR_INTEGERS);
    }
}

static bool has_suffix(const char *text, const char *suffix) {
    size_t text_length = strlen(text);
    size_t suffix_length = strlen(suffix);
    return text_length >= suffix_length && strcmp(text + text_length - suffix_length, suffix) == 0;
}

static bool is_shared_math_path(const char *path) {
    return strncmp(path, "math/", 5) == 0 || strncmp(path, "math\\", 5) == 0 ||
           strstr(path, "libraries/math/") != NULL || strstr(path, "libraries\\math\\") != NULL;
}

static bool segment_is(const char *segment, size_t length, const char *name) {
    return strlen(name) == length && memcmp(segment, name, length) == 0;
}

static int fits_linux32_folder(const char *name, size_t length, TargetCPU cpu) {
    (void)cpu;
    if (segment_is(name, length, "i386")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_I386;
#else
        return 0;
#endif
    }
    if (segment_is(name, length, "arm32")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_ARM32 || cpu == TARGET_CPU_ARM32HF;
#else
        return 0;
#endif
    }
    if (segment_is(name, length, "mips32")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_MIPS || cpu == TARGET_CPU_MIPSEL;
#else
        return 0;
#endif
    }
    if (segment_is(name, length, "mips")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_MIPS || cpu == TARGET_CPU_MIPS64;
#else
        return cpu == TARGET_CPU_MIPS64;
#endif
    }
    if (segment_is(name, length, "mipsel")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_MIPSEL || cpu == TARGET_CPU_MIPS64LE;
#else
        return cpu == TARGET_CPU_MIPS64LE;
#endif
    }
    if (segment_is(name, length, "ppc32")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_POWERPC;
#else
        return 0;
#endif
    }
    if (segment_is(name, length, "m68k")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_M68K;
#else
        return 0;
#endif
    }
    if (segment_is(name, length, "sh4")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_SH4;
#else
        return 0;
#endif
    }
    if (segment_is(name, length, "sparc32")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_SPARC;
#else
        return 0;
#endif
    }
    if (segment_is(name, length, "arc700")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_ARC700;
#else
        return 0;
#endif
    }
    if (segment_is(name, length, "riscv32")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_RISCV32;
#else
        return 0;
#endif
    }
    if (segment_is(name, length, "loong32")) {
#ifdef RAZUM_LINUX32_ENCODER
        return cpu == TARGET_CPU_LOONG32;
#else
        return 0;
#endif
    }
    return -1;
}

static bool fits_cpu(const char *path, TargetCPU cpu) {
    for (const char *segment = path; *segment != '\0';) {
        size_t length = strcspn(segment, "/\\");
        static const char generic64[] = "native-asm-generic64";
        static const char non_x64[] = "native-non-x64";
        if (length == sizeof non_x64 - 1 && memcmp(segment, non_x64, length) == 0) {
            if (cpu == TARGET_CPU_X64) {
                return false;
            }
        } else if (length == sizeof generic64 - 1 && memcmp(segment, generic64, length) == 0) {
            if (cpu != TARGET_CPU_ARM64 && cpu != TARGET_CPU_RISCV64 && cpu != TARGET_CPU_LOONG64 &&
                cpu != TARGET_CPU_S390X && !is_wasm_cpu(cpu)) {
                return false;
            }
        } else if (length > 7 && memcmp(segment, "native-", 7) == 0) {
            if (segment_is(segment + 7, length - 7, "ppc64")) {
                if (cpu != TARGET_CPU_PPC64 && cpu != TARGET_CPU_PPC64LE) {
                    return false;
                }
            } else if (segment_is(segment + 7, length - 7, "ppc64be")) {
                if (cpu != TARGET_CPU_PPC64) {
                    return false;
                }
            } else if (segment_is(segment + 7, length - 7, "ppc64le")) {
                if (cpu != TARGET_CPU_PPC64LE) {
                    return false;
                }
            } else if (segment_is(segment + 7, length - 7, "mips64")) {
                if (cpu != TARGET_CPU_MIPS64 && cpu != TARGET_CPU_MIPS64LE) {
                    return false;
                }
            } else if (segment_is(segment + 7, length - 7, "mips64be")) {
                if (cpu != TARGET_CPU_MIPS64) {
                    return false;
                }
            } else if (segment_is(segment + 7, length - 7, "mips64le")) {
                if (cpu != TARGET_CPU_MIPS64LE) {
                    return false;
                }
            } else if (segment_is(segment + 7, length - 7, "wasm64")) {
                if (!is_wasm_cpu(cpu)) {
                    return false;
                }
            } else {
                int linux32_match = fits_linux32_folder(segment + 7, length - 7, cpu);
                if (linux32_match == 0) {
                    return false;
                }
                if (linux32_match < 0) {
                    TargetCPU selected = target_cpu_from_name(segment + 7, length - 7);
                    bool shared_math = selected == TARGET_CPU_ARM64 && is_shared_math_path(path) &&
                                       (cpu == TARGET_CPU_RISCV64 || is_wasm_cpu(cpu) ||
                                        cpu == TARGET_CPU_LOONG64 || cpu == TARGET_CPU_S390X ||
                                        cpu == TARGET_CPU_PPC64 || cpu == TARGET_CPU_PPC64LE ||
                                        cpu == TARGET_CPU_MIPS64 || cpu == TARGET_CPU_MIPS64LE ||
                                        cpu == TARGET_CPU_SPARC64
#ifdef RAZUM_LINUX32_ENCODER
                                        || linux32_cpu(cpu)
#endif
                                       );
                    if (selected != TARGET_CPU_COUNT && selected != cpu && !shared_math) {
                        return false;
                    }
                }
            }
        }
        segment += length + (segment[length] != '\0');
    }
    return true;
}

static bool path_has_segment(const char *path, const char *name) {
    size_t length = strlen(name);
    for (const char *segment = path; segment != NULL; segment = strchr(segment, '/')) {
        segment += *segment == '/';
        if (strncmp(segment, name, length) == 0 && (segment[length] == '/' || segment[length] == '.' || segment[length] == '\0')) {
            return true;
        }
    }
    return false;
}

static bool is_darwin_shared_crypto(const char *path) {
    return strncmp(path, "crypt/cipher/linux/", 19) == 0 ||
           strncmp(path, "crypt/hash/linux/", 17) == 0 ||
           strncmp(path, "crypt/hmac/linux/", 17) == 0 ||
           strncmp(path, "crypt/kdf/linux/", 16) == 0;
}

static bool is_darwin_shared_gui(const char *path) {
    return (strncmp(path, "gui/render/linux/", 17) == 0 && strstr(path, "gui_fill_pixels.rz") == NULL) ||
           (strncmp(path, "gui/font/linux/", 15) == 0 && strcmp(path, "gui/font/linux/gui_font_read.rz") != 0) ||
           strncmp(path, "gui/typography/linux/", 21) == 0 ||
           strncmp(path, "gui/theme/linux/", 16) == 0 ||
           strncmp(path, "gui/input/linux/", 16) == 0;
}

static bool fits_target(const char *path, Target target, TargetCPU cpu) {
    bool has_native_coro = (!is_posix_libc_target(target) && target != TARGET_UEFI && cpu == TARGET_CPU_X64) ||
                           (is_linux_like(target) && (cpu == TARGET_CPU_ARM64 || cpu == TARGET_CPU_RISCV64));
    if (path_has_segment(path, "native-coro") && !has_native_coro) {
        return false;
    }
    if (path_has_segment(path, "native-no-coro") && has_native_coro) {
        return false;
    }
    if (!fits_cpu(path, cpu)) {
        return false;
    }
    if (cpu == TARGET_CPU_WASM32 && target != TARGET_WASIP2) {
        if (path_has_segment(path, "linux") || path_has_segment(path, "windows") ||
            path_has_segment(path, "winsock") || path_has_segment(path, "darwin") ||
            path_has_segment(path, "filesystem") || path_has_segment(path, "os_fs")) {
            return false;
        }
        return true;
    }
    if (path_has_segment(path, "wasm")) {
        return false;
    }
    if (is_posix_libc_target(target) || target == TARGET_UEFI) {
        if (path_has_segment(path, "windows") || path_has_segment(path, "winsock")) {
            return false;
        }
        if (path_has_segment(path, "linux") && !is_darwin_shared_crypto(path) && !is_darwin_shared_gui(path)) {
            return false;
        }
        return true;
    }
    if (path_has_segment(path, "darwin")) {
        return false;
    }
    if (target == TARGET_WINDOWS) {
        return !path_has_segment(path, "linux");
    }
    return !path_has_segment(path, "windows") && !path_has_segment(path, "winsock");
}

static const char *const WINDOWS_ONLY_LIBRARIES[] = {"windows", "winsock"};
static const char *const WASM_UNSUPPORTED_LIBRARIES[] = {"net", "http", "threads", "process", "gui", "android", "archive"};

static bool is_windows_only_library(const char *name, size_t length) {
    for (size_t index = 0; index < sizeof WINDOWS_ONLY_LIBRARIES / sizeof WINDOWS_ONLY_LIBRARIES[0]; index++) {
        if (strlen(WINDOWS_ONLY_LIBRARIES[index]) == length && strncmp(WINDOWS_ONLY_LIBRARIES[index], name, length) == 0) {
            return true;
        }
    }
    return false;
}

static bool is_wasm_unsupported_library(const char *name, size_t length) {
    for (size_t index = 0; index < sizeof WASM_UNSUPPORTED_LIBRARIES / sizeof WASM_UNSUPPORTED_LIBRARIES[0]; index++) {
        if (strlen(WASM_UNSUPPORTED_LIBRARIES[index]) == length && strncmp(WASM_UNSUPPORTED_LIBRARIES[index], name, length) == 0) {
            return true;
        }
    }
    return false;
}

typedef struct {
    const char *name;
    size_t length;
    int start;
    int end;
} EmbeddedTopRange;

static EmbeddedTopRange embedded_ranges[64];
static int embedded_range_count = 0;
static bool embedded_ranges_ready = false;

static void init_embedded_ranges(void) {
    if (embedded_ranges_ready) {
        return;
    }
    embedded_ranges_ready = true;
    for (int i = 0; i < EMBEDDED_FILE_COUNT; i++) {
        const char *path = EMBEDDED_FILES[i].path;
        size_t len = strcspn(path, "/.");
        if (embedded_range_count > 0 && embedded_ranges[embedded_range_count - 1].length == len &&
            memcmp(embedded_ranges[embedded_range_count - 1].name, path, len) == 0) {
            embedded_ranges[embedded_range_count - 1].end = i + 1;
        } else if (embedded_range_count < 64) {
            embedded_ranges[embedded_range_count++] = (EmbeddedTopRange){path, len, i, i + 1};
        }
    }
}

static const char *canonical_embedded_relative(const char *relative) {
    if (strcmp(relative, "fmt") == 0) {
        return "stdio";
    }
    static const char *const OS_SUBMODULES[] = {"linux", "windows", "winsock", "darwin", "filesystem"};
    for (size_t i = 0; i < sizeof OS_SUBMODULES / sizeof OS_SUBMODULES[0]; i++) {
        size_t len = strlen(OS_SUBMODULES[i]);
        if (strncmp(relative, OS_SUBMODULES[i], len) == 0 &&
            (relative[len] == '\0' || relative[len] == '/')) {
            return joined("os/", relative, "");
        }
    }
    return relative;
}

static bool is_eager_embedded_package(const char *relative) {
    if (load_all_embedded) {
        return true;
    }
    if (strstr(relative, "internal") != NULL || strstr(relative, "coro") != NULL) {
        return true;
    }
    static const char *const EAGER[] = {"stdio", "program", "array", "internal", "testing"};
    for (size_t i = 0; i < sizeof EAGER / sizeof EAGER[0]; i++) {
        size_t len = strlen(EAGER[i]);
        if (strncmp(relative, EAGER[i], len) == 0 && (relative[len] == '\0' || relative[len] == '/')) {
            return true;
        }
    }
    return false;
}

static void queue_lazy_embedded(Loader *loader, int index) {
    if (loader->lazy_state == NULL) {
        loader->lazy_state = arena_alloc((size_t)(EMBEDDED_FILE_COUNT > 0 ? EMBEDDED_FILE_COUNT : 1));
        memset(loader->lazy_state, 0, (size_t)(EMBEDDED_FILE_COUNT > 0 ? EMBEDDED_FILE_COUNT : 1));
    }
    if (loader->lazy_state[index] != 0) {
        return;
    }
    loader->lazy_state[index] = 1;
    if (loader->lazy_count == loader->lazy_capacity) {
        int next = loader->lazy_capacity == 0 ? 128 : loader->lazy_capacity * 2;
        int *grown = arena_alloc((size_t)next * sizeof *grown);
        if (loader->lazy_count > 0) {
            memcpy(grown, loader->lazy_indices, (size_t)loader->lazy_count * sizeof *grown);
        }
        loader->lazy_indices = grown;
        loader->lazy_capacity = next;
    }
    loader->lazy_indices[loader->lazy_count++] = index;
}

static bool flush_lazy_embedded(Loader *loader) {
    bool loaded_any = false;
    for (int i = 0; i < loader->lazy_count; i++) {
        int idx = loader->lazy_indices[i];
        if (loader->lazy_state[idx] != 1) {
            continue;
        }
        const EmbeddedFile *embedded = &EMBEDDED_FILES[idx];
        if (embedded_symbols_match(&loader->idents, embedded->symbols)) {
            loader->lazy_state[idx] = 2;
            parse_source(loader, joined(EMBEDDED_PREFIX, embedded->path, ""), embedded->text, strlen(embedded->text), true);
            loaded_any = true;
        }
    }
    return loaded_any;
}

static bool load_embedded(Loader *loader, const char *relative) {
    relative = canonical_embedded_relative(relative);
    char *hit_key = joined("\x01", relative, "");
    if (was_loaded(loader, hit_key)) {
        return true;
    }
    char *miss_key = joined("\x02", relative, "");
    if (was_loaded(loader, miss_key)) {
        return false;
    }
    static const char PRIVATE_STDIO[] = "stdio/internal/";
    static const char PRIVATE_TEXT[] = "text/internal/";
    static const char PRIVATE_MATH[] = "math/internal/";
    static const char STDIO_INPUT[] = "stdio/input/";
    init_embedded_ranges();
    char *file = joined(relative, ".rz", "");
    char *folder = joined(relative, "/", "");
    size_t folder_length = strlen(folder);
    size_t top_len = strcspn(relative, "/.");
    int scan_start = 0;
    int scan_end = 0;
    for (int r = 0; r < embedded_range_count; r++) {
        if (embedded_ranges[r].length == top_len && memcmp(embedded_ranges[r].name, relative, top_len) == 0) {
            scan_start = embedded_ranges[r].start;
            scan_end = embedded_ranges[r].end;
            break;
        }
    }
    if (scan_start == scan_end) {
        return false;
    }
    bool includes_private_stdio = strncmp(folder, PRIVATE_STDIO, sizeof PRIVATE_STDIO - 1) == 0;
    bool includes_private_text = strncmp(folder, PRIVATE_TEXT, sizeof PRIVATE_TEXT - 1) == 0;
    bool includes_private_math = strncmp(folder, PRIVATE_MATH, sizeof PRIVATE_MATH - 1) == 0;
    bool eager = is_eager_embedded_package(relative);
    int match_count = 0;
    bool single_file = false;
    for (int index = scan_start; index < scan_end; index++) {
        const EmbeddedFile *embedded = &EMBEDDED_FILES[index];
        bool exact = strcmp(embedded->path, file) == 0;
        bool in_folder = strncmp(embedded->path, folder, folder_length) == 0 && has_suffix(embedded->path, ".rz");
        if ((exact || in_folder) &&
            (includes_private_stdio || strncmp(embedded->path, PRIVATE_STDIO, sizeof PRIVATE_STDIO - 1) != 0) &&
            (includes_private_text || strncmp(embedded->path, PRIVATE_TEXT, sizeof PRIVATE_TEXT - 1) != 0) &&
            (includes_private_math || strncmp(embedded->path, PRIVATE_MATH, sizeof PRIVATE_MATH - 1) != 0) &&
            fits_target(embedded->path, loader->program->target, loader->program->cpu)) {
            match_count++;
            single_file |= exact;
        }
    }
    if (match_count == 0) {
        is_loaded(loader, miss_key);
        return false;
    }
    if (single_file || match_count <= 8) {
        eager = true;
    }
    bool riscv64_input = false;
    for (int index = scan_start; index < scan_end; index++) {
        const EmbeddedFile *embedded = &EMBEDDED_FILES[index];
        bool in_folder = strncmp(embedded->path, folder, folder_length) == 0 && has_suffix(embedded->path, ".rz");
        if ((strcmp(embedded->path, file) == 0 || in_folder) &&
            (includes_private_stdio || strncmp(embedded->path, PRIVATE_STDIO, sizeof PRIVATE_STDIO - 1) != 0) &&
            (includes_private_text || strncmp(embedded->path, PRIVATE_TEXT, sizeof PRIVATE_TEXT - 1) != 0) &&
            (includes_private_math || strncmp(embedded->path, PRIVATE_MATH, sizeof PRIVATE_MATH - 1) != 0) &&
            fits_target(embedded->path, loader->program->target, loader->program->cpu)) {
            if (eager || (embedded->symbols != NULL && embedded->symbols[0] == '*')) {
                parse_source(loader, joined(EMBEDDED_PREFIX, embedded->path, ""), embedded->text, strlen(embedded->text), true);
            } else {
                queue_lazy_embedded(loader, index);
            }
            riscv64_input |= is_linux_like(loader->program->target) && loader->program->cpu == TARGET_CPU_RISCV64 && strncmp(embedded->path, STDIO_INPUT, sizeof STDIO_INPUT - 1) == 0;
        }
    }
    if (riscv64_input) {
        load_embedded(loader, "stdio/internal/native-riscv64");
    }
    is_loaded(loader, hit_key);
    return true;
}

static void load_disk_file(Loader *loader, const char *path) {
    size_t length = 0;
    char *text = read_file(path, &length);
    if (text == NULL) {
        fatal_error("cannot read %s", path);
    }
    record_input(&loader->inputs, 'F', path, text, length);
    parse_source(loader, path, text, length, true);
}

static void list_input_files(Loader *loader, const char *folder, char kind, PointerList *paths) {
    int first = paths->count;
    PathKind status = loader->inputs == NULL ? PATH_MISSING : path_kind(folder);
    list_files(folder, input_list_extension(kind), input_list_recursive(kind), paths);
    record_input_list(&loader->inputs, kind, folder, status, paths, first);
}

static void load_disk_units(Loader *loader, const char *folder) {
    PointerList paths = {0};
    list_input_files(loader, folder, INPUT_ASSEMBLY_TREE, &paths);
    for (int index = 0; index < paths.count; index++) {
        const char *path = LIST_AT(paths, const char, index);
        if (!fits_cpu(path + strlen(folder), loader->program->cpu) || is_loaded(loader, path)) {
            continue;
        }
        size_t length = 0;
        AsmUnit *unit = arena_alloc(sizeof *unit);
        unit->origin = path;
        unit->text = read_file(path, &length);
        if (unit->text == NULL) {
            fatal_error("cannot read %s", path);
        }
        record_input(&loader->inputs, 'F', path, unit->text, length);
        arena_list_push(loader->units, unit);
    }
    free(paths.items);
}

static bool load_disk(Loader *loader, const char *base, const char *relative) {
    char *file = joined(base, relative, ".rz");
    char *folder = joined(base, relative, "");
    if (path_kind(file) == PATH_FILE) {
        load_disk_file(loader, file);
        return true;
    }
    record_input(&loader->inputs, 'f', file, NULL, 0);
    if (path_kind(folder) != PATH_DIRECTORY) {
        record_input(&loader->inputs, 'd', folder, NULL, 0);
        return false;
    }
    PointerList paths = {0};
    list_input_files(loader, folder, INPUT_RAZUM_TREE, &paths);
    for (int index = 0; index < paths.count; index++) {
        const char *path = LIST_AT(paths, const char, index);
        if (fits_cpu(path + strlen(folder), loader->program->cpu)) {
            load_disk_file(loader, path);
        }
    }
    free(paths.items);
    load_disk_units(loader, folder);
    return true;
}

static const char *library_names(Target target, TargetCPU cpu) {
    TextBuffer names = {0};
    for (int index = 0; index < EMBEDDED_FILE_COUNT; index++) {
        const char *path = EMBEDDED_FILES[index].path;
        size_t length = strcspn(path, "/.");
        if (!has_suffix(path, ".rz") || !fits_target(path, target, cpu) || ((is_linux_like(target) || is_posix_libc_target(target) || target == TARGET_UEFI) && is_windows_only_library(path, length))) {
            continue;
        }
        char *name = arena_copy_text(path, length);
        if (names.data == NULL || strstr(names.data, name) == NULL) {
            text_append(&names, names.length > 0 ? ", " : "");
            text_append(&names, name);
        }
    }
    return names.data != NULL ? names.data : "none";
}

static void load_import(Loader *loader, Import *import) {
    char *relative = arena_copy_text(import->name, strlen(import->name));
    for (char *cursor = relative; *cursor != '\0'; cursor++) {
        if (*cursor == '.') {
            *cursor = '/';
        }
    }
    const char *base = directory_of(import->source_path);
    size_t prefix_length = strlen(EMBEDDED_PREFIX);
    bool is_library_file = strncmp(base, EMBEDDED_PREFIX, prefix_length) == 0;
    bool is_platform_library = strcmp(relative, "windows") == 0 || strcmp(relative, "linux") == 0 || strcmp(relative, "darwin") == 0;
    bool found = is_platform_library ? false
               : is_library_file     ? load_embedded(loader, joined(base + prefix_length, relative, ""))
                                     : load_disk(loader, base, relative);
    for (int index = 0; !found && !is_platform_library && index < loader->folders.count; index++) {
        const char *folder = LIST_AT(loader->folders, const char, index);
        found = strcmp(base, folder) != 0 && load_disk(loader, folder, relative);
    }
    if (!found && loader->program->cpu == TARGET_CPU_WASM32 && loader->program->target != TARGET_WASIP2 && !is_library_file && is_wasm_unsupported_library(relative, strcspn(relative, "/"))) {
        diagnostic_source_path = import->source_path;
        compile_error(import->line, import->column, "the '%.*s' library requires native OS support and is not available on WebAssembly (wasip1-wasm)",
                      (int)strcspn(relative, "/"), relative);
    }
    if (!found && (is_linux_like(loader->program->target) || is_posix_libc_target(loader->program->target) || loader->program->target == TARGET_UEFI) && !is_library_file && is_windows_only_library(relative, strcspn(relative, "/"))) {
        diagnostic_source_path = import->source_path;
        compile_error(import->line, import->column, "the %.*s library uses Windows and is not available on this target",
                      (int)strcspn(relative, "/"), relative);
    }
    if (!found && load_embedded(loader, relative)) {
        import->resolved_prefix = joined(EMBEDDED_PREFIX, canonical_embedded_relative(relative), "");
        return;
    }
    if (!found) {
        diagnostic_source_path = import->source_path;
        Suggestion suggest;
        suggest_init(&suggest, import->name);
        for (int index = 0; index < EMBEDDED_FILE_COUNT; index++) {
            const char *path = EMBEDDED_FILES[index].path;
            size_t len = strcspn(path, "/.");
            if (has_suffix(path, ".rz") && fits_target(path, loader->program->target, loader->program->cpu) &&
                !((is_linux_like(loader->program->target) || is_posix_libc_target(loader->program->target) || loader->program->target == TARGET_UEFI) && is_windows_only_library(path, len))) {
                suggest_consider(&suggest, import->name, arena_copy_text(path, len));
            }
        }
        if (suggest.best != NULL) {
            compile_error(import->line, import->column,
                          "unknown library or module '%s'; did you mean '%s'? (built in: %s)",
                          import->name, suggest.best, library_names(loader->program->target, loader->program->cpu));
        }
        compile_error(import->line, import->column,
                      "unknown library or module '%s': no %s.rz file or %s folder next to this file, the main file or an -I folder, and no built-in library of that name (built in: %s)",
                      import->name, relative, relative, library_names(loader->program->target, loader->program->cpu));
    }
}

static void add_embedded_units(PointerList *units, Target target, TargetCPU cpu) {
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(cpu)) {
        return;
    }
#endif
    for (int index = 0; index < EMBEDDED_FILE_COUNT; index++) {
        if (has_suffix(EMBEDDED_FILES[index].path, ".asm") && fits_target(EMBEDDED_FILES[index].path, target, cpu)) {
            AsmUnit *unit = arena_alloc(sizeof *unit);
            unit->origin = joined(EMBEDDED_PREFIX, EMBEDDED_FILES[index].path, "");
            unit->text = EMBEDDED_FILES[index].text;
            arena_list_push(units, unit);
        }
    }
}

static bool defines_main(const Program *program) {
    for (int index = 0; index < program->functions.count; index++) {
        if (strcmp(LIST_AT(program->functions, Function, index)->name, "main") == 0) {
            return true;
        }
    }
    return false;
}

static void append_all(PointerList *target, const PointerList *source) {
    for (int index = 0; index < source->count; index++) {
        arena_list_push(target, source->items[index]);
    }
}

static void load_module_siblings(Loader *loader, const char *main_path) {
    const char *base = directory_of(main_path);
    size_t length = strlen(base);
    const char *folder = length == 0 ? "." : arena_copy_text(base, length - 1);
    PointerList paths = {0};
    const char *platform = loader->program->target == TARGET_WINDOWS ? "windows" :
                           (is_posix_libc_target(loader->program->target) || loader->program->target == TARGET_UEFI) ? "darwin" : "linux";
    list_input_files(loader, folder, INPUT_MODULE_FOLDER, &paths);
    list_input_files(loader, joined(folder, "/", platform), INPUT_MODULE_FOLDER, &paths);
    const char *name = folder;
    for (const char *cursor = folder; *cursor != '\0'; cursor++) {
        name = *cursor == '/' || *cursor == '\\' ? cursor + 1 : name;
    }
    if (strcmp(name, platform) == 0 && name != folder) {
        const char *parent = arena_copy_text(folder, (size_t)(name - folder) - 1);
        list_input_files(loader, parent, INPUT_MODULE_FOLDER, &paths);
    }
    for (int index = 0; index < paths.count; index++) {
        const char *path = LIST_AT(paths, const char, index);
        if (was_loaded(loader, path)) {
            continue;
        }
        size_t text_length = 0;
        char *text = read_file(path, &text_length);
        if (text == NULL) {
            loader->inputs = NULL;
            continue;
        }
        record_input(&loader->inputs, 'F', path, text, text_length);
        if (template_set(path) != NOT_A_TEMPLATE) {
            parse_source(loader, path, text, text_length, true);
            continue;
        }
        Program sibling = {0};
        diagnostic_source_path = path;
        parse_file(tokenize_module(text, text_length), &sibling, path, text, true);
        if (defines_main(&sibling)) {
            continue;
        }
        is_loaded(loader, path);
        ident_set_scan(&loader->idents, text, text_length);
        append_all(&loader->program->imports, &sibling.imports);
        append_all(&loader->program->structs, &sibling.structs);
        append_all(&loader->program->enums, &sibling.enums);
        append_all(&loader->program->globals, &sibling.globals);
        append_all(&loader->program->functions, &sibling.functions);
    }
    free(paths.items);
    diagnostic_source_path = main_path;
}

LoadedProgram load_program(const char *main_path, const char *main_text, size_t main_length, Target target, TargetCPU cpu,
                           bool allow_module, TextBuffer *inputs) {
    LoadedProgram result = {0};
    result.program = arena_alloc(sizeof *result.program);
    result.program->main_path = main_path;
    result.program->target = target;
    result.program->cpu = cpu;
    Loader loader = {.program = result.program, .units = &result.units, .inputs = inputs};
    arena_list_push(&loader.folders, directory_of(main_path));
    for (int index = 0; index < import_folders.count; index++) {
        const char *folder = LIST_AT(import_folders, const char, index);
        size_t length = strlen(folder);
        bool ends_in_slash = length > 0 && (folder[length - 1] == '/' || folder[length - 1] == '\\');
        arena_list_push(&loader.folders, ends_in_slash ? (char *)folder : joined(folder, "/", ""));
    }
    add_embedded_units(&result.units, target, cpu);
    diagnostic_source_path = main_path;
    record_input(&loader.inputs, 'F', main_path, main_text, main_length);
    parse_source(&loader, main_path, main_text, main_length, false);
    result.is_module = allow_module && diagnostic_count == 0 && !defines_main(result.program);
    if (result.is_module) {
        load_module_siblings(&loader, main_path);
    }
    int import_cursor = 0;
    for (;;) {
        bool progress = false;
        while (import_cursor < result.program->imports.count) {
            load_import(&loader, LIST_AT(result.program->imports, Import, import_cursor++));
            progress = true;
        }
        if (flush_lazy_embedded(&loader)) {
            progress = true;
        }
        if (!progress) {
            break;
        }
    }
    if (inputs != NULL && loader.inputs == NULL) {
        inputs->length = 0;
    }
    return result;
}
