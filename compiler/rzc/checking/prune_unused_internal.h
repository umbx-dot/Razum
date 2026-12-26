#pragma once

#include "checking/checking.h"

typedef struct {
    const Function *function;
    int *reads;
    int *writes;
    bool has_asm;
} LocalUsage;

bool prune_unused_is_pure_expression(const Expression *expr);
void prune_unused_scan_stmt_usage(LocalUsage *usage, const Statement *stmt);
void prune_unused_unreachable_and_self_assign(const Function *function, Statement *stmt);
bool prune_unused_strip_dead_declarations(Statement *stmt);
int prune_unused_classify_declaration(const Statement *stmt, const Symbol *sym);
