#pragma once

#include <stdbool.h>

#include "syntax/syntax.h"

bool statement_writes_symbol(const Statement *statement, const Symbol *symbol);

bool always_returns(const Statement *statement);
bool contains_asm(const Statement *statement);
bool ends_with_asm(const Statement *body);
bool runs_on_one_thread(const Program *program, bool foreign_calls, bool reachable_only);
void mark_used_functions(Program *program);
void inline_small_call(Expression *call);
void optimize_program(Program *program);
