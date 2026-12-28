#pragma once

#include <stdbool.h>

#include "syntax/syntax.h"

int verify_program(const Program *program, bool json_output);
void verify_elide_bounds(Program *program, bool contracts_verified);
