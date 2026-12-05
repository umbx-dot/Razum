#include "checking/inferred_local.h"

#include <string.h>

bool inferred_local_is_name(const Expression *expression, const char *name) {
    return expression != NULL && expression->kind == EXPRESSION_NAME && strcmp(expression->name.name, name) == 0;
}
