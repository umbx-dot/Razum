#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

uintptr_t start_process(const char *const *arguments, const char *directory);
int finish_process(uintptr_t process);
int process_worker_count(void);
int run_process(const char *const *arguments, const char *directory);
int run_process_output(const char *const *arguments, const char *directory, const char *output);
bool find_program(const char *name, char *path, size_t size);
long process_id(void);
bool stderr_is_tty(void);

#ifndef _WIN32
int run_process_with_input(const char *const *arguments, const char *directory, const char *input);
#endif
