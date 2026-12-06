#pragma once

#include "syntax/syntax.h"

typedef enum {
    REFERENCE_PARAMETER_VALUE,
    REFERENCE_PARAMETER_STORAGE,
    REFERENCE_PARAMETER_CONTENTS,
} ReferenceParameterKind;

typedef struct ReferenceParameter ReferenceParameter;
struct ReferenceParameter {
    int index;
    ReferenceParameterKind kind;
    int offset;
    const ReferenceParameter *next;
};

typedef struct {
    const Symbol *symbol;
    int offset;
} ReferencePlace;

typedef struct {
    const Symbol *local;
    const ReferenceParameter *parameters;
    bool nonheap;
    ReferencePlace target;
    const Expression *allocation;
    bool fresh;
    bool prior_generation;
    bool released;
    bool interior;
} ReferenceOrigin;

typedef struct ReferenceFact ReferenceFact;
struct ReferenceFact {
    int offset;
    ReferenceOrigin origin;
    const ReferenceFact *next;
};

typedef struct ReferenceBinding ReferenceBinding;
struct ReferenceBinding {
    const Symbol *symbol;
    const ReferenceFact *facts;
    const ReferenceBinding *previous;
};

typedef struct {
    const ReferenceBinding *head;
    const ReferenceParameter *released_parameters;
    bool reachable;
    bool checks_free;
} ReferenceState;

typedef struct {
    ReferenceState normal;
    ReferenceState broken;
    ReferenceState continued;
} ReferenceFlow;

typedef struct ReferenceWrite ReferenceWrite;
struct ReferenceWrite {
    int parameter;
    int offset;
    bool interior;
    const ReferenceParameter *source;
    const ReferenceWrite *next;
};

typedef struct ReferenceSummary {
    const Function *function;
    const ReferenceParameter *returns;
    const ReferenceParameter *interior_returns;
    const ReferenceParameter *retains;
    const ReferenceParameter *releases;
    const ReferenceParameter *accesses;
    const ReferenceParameter *replaces;
    const ReferenceWrite *writes;
    PointerList callers;
    bool queued;
    bool calls_release;
    bool returns_allocation;
} ReferenceSummary;

typedef struct {
    const Function *function;
    ReferenceSummary *summary;
    bool infer_aliases;
    bool report;
    bool reference_result;
    bool check_calls;
    bool infer_heap_effects;
    bool inspect_factory;
    bool saw_allocation_return;
    bool other_return;
    int loop_depth;
} ReferenceCheck;

static inline bool tracks_reference(ValueType type) {
    return type == TYPE_POINTER || type == TYPE_STRING || type == TYPE_FUNCTION;
}

bool reference_shape_has_slots(const Shape *shape);
bool reference_parameters_overlap(const ReferenceParameter *first, const ReferenceParameter *second);
const ReferenceParameter *reference_parameters_add(const ReferenceParameter *list, const ReferenceParameter *parameter);
const ReferenceParameter *reference_parameters_union(const ReferenceParameter *first, const ReferenceParameter *second);
const ReferenceParameter *reference_parameters_release(const ReferenceParameter *first, const ReferenceParameter *second);
ReferenceState reference_update_allocation(ReferenceState state, ReferenceOrigin generation, bool advance);
const ReferenceFact *reference_facts_update_allocation(const ReferenceFact *facts, ReferenceOrigin generation, bool advance);
void reference_check_heap_access(ReferenceCheck *check, ReferenceState state, const Expression *pointer);
void reference_check_released_access(ReferenceCheck *check, ReferenceState state, ReferenceOrigin origin, const Expression *pointer);
ReferenceState reference_check_free(ReferenceCheck *check, ReferenceState before, ReferenceState after, ReferenceOrigin origin,
                                    const Expression *argument, const Function *target);
ReferenceState reference_apply_heap_effects(ReferenceCheck *check, ReferenceState before, ReferenceState after, const Expression *call);
ReferenceOrigin reference_union(ReferenceOrigin first, ReferenceOrigin second);
ReferenceOrigin reference_parameter(const Symbol *symbol, ReferenceParameterKind kind, int offset);
ReferencePlace reference_place(const Expression *place);
void expose_reference_place(const Expression *place);
ReferenceOrigin reference_value(ReferenceCheck *check, ReferenceState state, const Expression *value);
ReferenceOrigin reference_storage(ReferenceCheck *check, ReferenceState state, const Expression *place);
ReferenceOrigin reference_argument(ReferenceCheck *check, ReferenceState state, const Expression *call,
                                   const ReferenceParameter *parameter);
void reference_watch_summary(ReferenceSummary *caller, ReferenceSummary *target);
ReferenceState reference_check_expression(ReferenceCheck *check, ReferenceState state, const Expression *expression);
ReferenceState reference_check_call(ReferenceCheck *check, ReferenceState state, const Expression *call);
ReferenceOrigin reference_call_result(ReferenceCheck *check, ReferenceState state, const Expression *call);
ReferenceOrigin reference_read(ReferenceCheck *check, ReferenceState state, const Expression *place);
ReferenceOrigin reference_read_place(ReferenceCheck *check, ReferenceState state, ReferencePlace place, int size);
ReferencePlace reference_output_place(ReferenceCheck *check, ReferenceState state, const Expression *pointer);
ReferencePlace reference_place_offset(ReferencePlace place, int offset);
ReferenceState reference_apply_writes(ReferenceCheck *check, ReferenceState state, const Expression *call);
ReferenceState reference_replace_output(ReferenceCheck *check, ReferenceState state, ReferencePlace place);
ReferenceState reference_write(ReferenceCheck *check, ReferenceState state, ReferencePlace place,
                               const ReferenceParameter *parameters, int offset, ReferenceOrigin source,
                               const Expression *value, bool may_write);
const ReferenceFact *reference_contents(ReferenceCheck *check, ReferenceState state, const Shape *shape, const Expression *value);
const ReferenceFact *reference_facts_put(const ReferenceFact *facts, int offset, ReferenceOrigin origin);
const ReferenceFact *reference_facts_range(const ReferenceFact *facts, int start, int size);
const ReferenceFact *reference_facts_replace(const ReferenceFact *facts, int start, int size, const ReferenceFact *contents);
const ReferenceFact *reference_facts_union(const ReferenceFact *first, const ReferenceFact *second);
const ReferenceFact *reference_facts_confirm_origins(const ReferenceFact *merged, const ReferenceFact *first, const ReferenceFact *second);
ReferenceState reference_store(ReferenceCheck *check, ReferenceState state, ReferencePlace place,
                               const Shape *shape, const Expression *value);
ReferenceState reference_store_indirect(ReferenceCheck *check, ReferenceState state, const Expression *target,
                                        const Expression *value);
const ReferenceBinding *reference_binding(ReferenceState state, const Symbol *symbol);
ReferenceState reference_bind(ReferenceState state, const Symbol *symbol, const ReferenceFact *facts);
ReferenceState reference_join(ReferenceState first, ReferenceState second, ReferenceState base);
ReferenceFlow analyze_reference_statement(ReferenceCheck *check, ReferenceState state, const Statement *statement);
ReferenceFlow analyze_reference_loop(ReferenceCheck *check, ReferenceState state, const Statement *statement);
int reference_truth(const Expression *condition);
void analyze_reference_lifetimes(const Function *function, ReferenceSummary *summary, bool report, bool check_calls, bool heap_effects);
ReferenceState reference_entry(const Function *function, bool checks_free);
bool reference_infer_factory(const Function *function);
void check_reference_output_escape(const Symbol *destination, const Expression *value, const Symbol *root);
bool check_reference_escape(const Symbol *destination, const Expression *value, const Symbol *root);
