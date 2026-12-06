#pragma once

#include "checking/checking.h"

typedef struct {
    int64_t minimum;
    int64_t maximum;
    bool has_integer;
    bool unknown;
    bool floating;
    bool wide_text;
} LocalRange;

typedef struct {
    unsigned steps;
    bool other_write;
    bool do_first;
    int64_t delta;
    const Expression *condition;
} LocalLoopRange;

bool inferred_local_adjustment(const Expression *value, const char *name);
bool inferred_local_address(const Expression *value, const char *name);
bool inferred_local_is_name(const Expression *expression, const char *name);
bool inferred_local_integer(const Expression *expression, int64_t *value);
bool inferred_local_add(int64_t first, int64_t next, int64_t *result);
void inferred_local_include(LocalRange *range, int64_t value);
void inferred_local_value(LocalRange *range, const Expression *value);
void inferred_local_loop_range(LocalRange *range, const LocalLoopRange *loop, const char *name);
LocalRange inferred_local_range(const Function *function, const Statement *declaration, LocalRange initial);
