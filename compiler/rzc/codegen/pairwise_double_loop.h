#pragma once

#include "codegen/codegen.h"

enum {
    PAIRWISE_MIN_N = 3,
    PAIRWISE_MAX_N = 8,
    PAIRWISE_MAX_TEMPS = 12,
    PAIRWISE_MAX_WRITES = 12,
    PAIRWISE_MAX_ARRAYS = 16,
    PAIRWISE_MAX_INVARIANTS = 4,
    PAIRWISE_REGISTERS = 16,
    PAIRWISE_FIRST_SAVED = 6
};

typedef struct {
    const Symbol *array;
    bool use_j;
    Operator op;
    Expression *value;
} PairwiseWrite;

typedef struct {
    int n;
    const Symbol *outer_index;
    const Symbol *inner_index;
    const Symbol *temps[PAIRWISE_MAX_TEMPS];
    Expression *temp_inits[PAIRWISE_MAX_TEMPS];
    int temp_count;
    PairwiseWrite writes[PAIRWISE_MAX_WRITES];
    int write_count;
    const Symbol *read_arrays[PAIRWISE_MAX_ARRAYS];
    int read_array_count;
    const Symbol *write_arrays[PAIRWISE_MAX_ARRAYS];
    int write_array_count;
    const Symbol *invariants[PAIRWISE_MAX_INVARIANTS];
    int invariant_count;
    bool avx;
} PairwiseDoubleLoop;

bool plan_pairwise_double_loop(PairwiseDoubleLoop *loop, const Statement *statement);
