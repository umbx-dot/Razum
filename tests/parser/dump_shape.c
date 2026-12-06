#include "dump_syntax.h"

void dump_shape(const Shape *shape) {
    if (shape == NULL) {
        printf(" -");
        return;
    }
    printf(" (t%d@%d:%d %d %d", shape->kind, shape->line, shape->column, shape->pointer_mode, shape->count);
    dump_string(shape->struct_name);
    if (shape->element != NULL) {
        dump_shape(shape->element);
    }
    for (int i = 0; i < shape->parameters.count; i++) {
        dump_shape(LIST_AT(shape->parameters, Shape, i));
    }
    if (shape->result != NULL) {
        dump_shape(shape->result);
    }
    if (shape->count_expression != NULL) {
        dump_expression(shape->count_expression);
    }
    printf(")");
}
