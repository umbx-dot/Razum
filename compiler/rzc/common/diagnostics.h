#pragma once

#include <setjmp.h>
#include <stdbool.h>
#include <stdnoreturn.h>

enum { DIAGNOSTIC_LIMIT = 100 };

extern const char *diagnostic_source_path;
extern jmp_buf *diagnostic_recovery;
extern int diagnostic_count;
extern bool diagnostic_silent;

bool diagnostic_try(void (*work)(void *context), void *context);
void register_diagnostic_source(const char *path, const char *text);
void clear_diagnostic_sources(void);

void compile_warning(int line, int column, const char *format, ...);
noreturn void compile_error(int line, int column, const char *format, ...);
noreturn void fatal_error(const char *format, ...);
