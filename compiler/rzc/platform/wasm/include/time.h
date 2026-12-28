#pragma once

typedef long clock_t;
#define CLOCKS_PER_SEC 1000000L

static inline clock_t clock(void) {
    return 0;
}
