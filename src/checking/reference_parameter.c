#include "checking/reference_lifetime.h"

#include "common/arena.h"

ReferenceOrigin reference_parameter(const Symbol *symbol, ReferenceParameterKind kind, int offset) {
    ReferenceParameter *parameter = arena_alloc(sizeof *parameter);
    parameter->index = symbol->parameter_number;
    parameter->kind = kind;
    parameter->offset = offset;
    return (ReferenceOrigin){.parameters = parameter};
}
