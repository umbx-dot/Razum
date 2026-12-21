#pragma once

#include "syntax/syntax.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"

#define CHECK_SCALAR_TYPES (CheckScalarType *)type_info(TYPE_UNKNOWN), TYPE_COUNT

CheckStoreValue store_value(const Expression *value);
CheckScalarOperand scalar_operand(const Expression *value);
#endif
