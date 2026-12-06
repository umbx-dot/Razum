#pragma once

#include <stdio.h>
#include "parsing/parsing.h"

void dump_bytes(const char *text, size_t length);
void dump_string(const char *text);
void dump_expression(const Expression *value);
void dump_shape(const Shape *shape);
void dump_statement(const Statement *statement);
void dump_program(const Program *program);
