#pragma once

#include "checking/checking.h"

typedef struct {
    const Program *program;
    Function *function;
    bool returns_owned_string;
    bool returns_owned_slice;
    int borrow_source;
    int returned_param;
} ReturnScan;

bool infer_ownership_is_owned_struct_shape(const Program *program, const Shape *shape);
bool infer_ownership_is_unsized_slice(const Shape *shape);
int infer_ownership_parameter_index_of(const Function *function, const char *name);
const char *infer_ownership_root_name_of(const Expression *expression);
bool infer_ownership_statement_mutates_param(const Program *program, const Statement *stmt, const char *name);
bool infer_ownership_statement_consumes_slice(const Program *program, const Statement *stmt, const char *name);
bool infer_ownership_expr_produces_owned_string(const Program *program, const Expression *expr);
void infer_ownership_scan_returns(ReturnScan *scan, const Statement *stmt);
