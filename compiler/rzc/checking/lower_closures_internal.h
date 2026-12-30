#pragma once

#include "checking/checking.h"

typedef struct {
    const char *name;
    Symbol *symbol;
    bool mutated;
} ClosureCapture;

typedef struct {
    Checker *checker;
    PointerList locals;
    PointerList captures;
} ClosureScan;

typedef struct {
    const char *var_name;
    Function *fn;
    PointerList cap_exprs;
    int scope_depth;
} ClosureBinding;

ClosureScan closure_scan(Checker *checker, Expression *literal);
void closure_scan_stmt(ClosureScan *scan, const Statement *stmt);
Expression *closure_clone_cap_arg(const Expression *src, int line, int col);
void closure_rewrite_mutated_stmt(Statement *stmt, const PointerList *mutated_names, PointerList *shadowed);
