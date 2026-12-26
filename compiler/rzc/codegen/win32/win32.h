#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/text_buffer.h"
#include "syntax/syntax.h"

enum {
    WIN_IAT_EXIT_PROCESS = 0,
    WIN_IAT_GET_STD_HANDLE = 1,
    WIN_IAT_WRITE_FILE = 2,
    WIN_IAT_GET_PROCESS_HEAP = 3,
    WIN_IAT_HEAP_ALLOC = 4,
    WIN_IAT_HEAP_FREE = 5,
    WIN_IAT_SLEEP = 6,
    WIN_IAT_GET_CMD_LINE = 7,
    WIN_IAT_GET_CURRENT_PID = 8,
    WIN_IAT_GET_TICK_COUNT = 9,
    WIN_IAT_DELETE_FILE = 10,
    WIN_IAT_CREATE_DIR = 11,
    WIN_IAT_CREATE_FILE = 12,
    WIN_IAT_READ_FILE = 13,
    WIN_IAT_CLOSE_HANDLE = 14,
    WIN_IAT_GET_FILE_ATTRS = 15,
    WIN_IAT_GET_FILE_SIZE = 16,
    WIN_IAT_MOVE_FILE = 17,
    WIN_IAT_REMOVE_DIR = 18,
    WIN_IAT_GET_CUR_DIR = 19,
    WIN_IAT_SET_CUR_DIR = 20,
    WIN_IAT_GET_ENV_VAR = 21,
    WIN_IAT_CREATE_THREAD = 22,
    WIN_IAT_SET_FILE_PTR = 23,
    WIN_IAT_COUNT = 24,
};

TextBuffer emit_win32_program(const Program *program, const char *dll_name);
TextBuffer emit_winarm64_program(const Program *program, const char *dll_name);
