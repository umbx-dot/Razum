#pragma once

#include "checking/checking.h"

typedef struct {
    bool go_write;
    bool go_read;
    bool main_write_after_go;
    int line;
    int col;
    const char *path;
} GlobalRaceInfo;

typedef struct {
    const Program *program;
    bool *concurrent;
    GlobalRaceInfo *info;
    bool in_go;
    bool seen_go;
    int mutex_depth;
} RaceScan;

void go_race_scan_stmt(RaceScan *scan, const Statement *stmt, const char *path);
