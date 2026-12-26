#pragma once

typedef struct {
    const char *best;
    int best_score;
    int limit;
} Suggestion;

void suggest_init(Suggestion *state, const char *target);
void suggest_consider(Suggestion *state, const char *target, const char *candidate);
const char *v3_syntax_hint(const char *name);
const char *missing_import_hint(const char *name);
