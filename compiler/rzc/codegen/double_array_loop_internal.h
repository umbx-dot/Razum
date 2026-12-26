#pragma once

#include "codegen/codegen.h"

#include <stdint.h>

enum { MAX_DOUBLE_ARRAY_OPS = 4 };

typedef struct {
    const Symbol *base;
    const Symbol *offset_symbol;
    int64_t offset_const;
} StrideAccess;

typedef struct {
    StrideAccess dst;
    StrideAccess src;
    Operator op;
} DoubleArrayOp;

typedef struct {
    const Symbol *index;
    Expression *bound;
    DoubleArrayOp ops[MAX_DOUBLE_ARRAY_OPS];
    int count;
    Expression *scale;
    bool avx;
} DoubleArrayLoop;

bool double_array_plan_loop(DoubleArrayLoop *loop, const Statement *statement, bool avx);
void double_array_emit_range_guard(FunctionContext *context, const StrideAccess *access, const Symbol *index,
                                   const Expression *bound, const char *scalar);
void double_array_emit_access_pointer(FunctionContext *context, const StrideAccess *access, const Symbol *index,
                                      const char *dest);
void double_array_emit_single_vector_op(FunctionContext *context, bool avx, Operator op, bool has_scale);
void double_array_emit_alias_check(FunctionContext *context, const DoubleArrayLoop *loop, const char *no_alias,
                                   const char *scalar);
