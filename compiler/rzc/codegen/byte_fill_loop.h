#pragma once

#include <stdint.h>

#include "codegen/codegen.h"

typedef enum {
    BYTE_FILL_CONST,
    BYTE_FILL_AFFINE,
    BYTE_FILL_COPY
} ByteFillKind;

typedef struct {
    ByteFillKind kind;
    const Symbol *index;
    Expression *bound;
    const Symbol *dst;
    const Symbol *src;
    const Symbol *const_sym;
    uint8_t mul;
    uint8_t add;
    uint8_t mask;
    bool inclusive;
} ByteFillLoop;

bool plan_byte_fill(ByteFillLoop *loop, const Statement *statement);
