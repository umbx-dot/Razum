#pragma once

#include "checking/declaration_names.h"

typedef struct ScopeEntry ScopeEntry;

typedef struct {
    const char *name;
    ScopeEntry *current;
    int uses;
} ScopeName;

struct ScopeEntry {
    Symbol *symbol;
    ScopeName *name;
    ScopeEntry *previous;
    int depth;
};

typedef struct {
    PointerList entries;
    PointerList names;
    DeclarationIndex name_index;
    int depth;
    Function *function;
    const Program *program;
} Scopes;

typedef struct {
    Program *program;
    Function *function;
    Scopes scopes;
    int loop_depth;
    int switch_depth;
    int go_scope_depth;
    int go_scope_loop_depth;
    const Symbol *go_scope_loop_var;
    const char *go_scope_wg;
    PointerList *go_scope_borrows;
    PointerList *hoist_target;
    PointerList *closure_bindings;
    PointerList defer_stack;
    int defer_break_base;
    int defer_continue_base;
    int temp_counter;
} Checker;

void check_program(Program *program, bool requires_main);
void check_helper_program(Program *program, const char *entry_name);
void check_globals(Program *program);
void check_global_declarations(Program *program);
void check_structs(const Program *program);
void infer_ownership(Program *program);
void resolve_count_here(const Program *program, Shape *shape);
void layout_struct(const Program *program, StructType *structure);
void resolve_shape(const Program *program, Shape *shape);
ValueType check_conditional(Checker *checker, Expression *expression);
void char_beside_integer(const Expression *other, Expression *text);
ValueType check_index(Checker *checker, Expression *expression);
ValueType check_field(Checker *checker, Expression *expression);
void check_initial_value(Checker *checker, Shape *shape, Expression *initial, const char *name);
void check_copy_source(Checker *checker, const Shape *target, Expression *value, const char *name);
void check_signatures(const Program *program, bool requires_main);
void check_function(Checker *checker, Function *function);
void enqueue_library_check(Program *program, Function *function);
void lower_multi_return(Function *function);
void prune_unused_locals(Function *function);
void check_program_warnings(Program *program, bool requires_main);
void lower_defer(Function *function);
void emit_active_defers(Checker *checker, PointerList *out, int target_base);
Statement *defer_save_return(Checker *checker, Statement *ret_stmt);
void lower_select(Checker *checker, Statement *statement);
void infer_function_result(Program *program, Function *function, int line, int column);
void infer_return_value(Checker *checker, Statement *statement);
void check_reference_lifetimes(const Program *program);
void check_nil_safety(const Program *program);
void check_go_races(const Program *program);
void check_go_scope_parent_access(Checker *checker, const Symbol *symbol, bool is_write, int line, int col);
void check_statement(Checker *checker, Statement *statement);
void check_block_statements(Checker *checker, Statement *statement);
void lower_range(Checker *checker, Statement *statement);
void lower_for_each(Checker *checker, Statement *statement);
void lower_go(Checker *checker, Statement *statement);
void infer_local_declaration(Checker *checker, Statement *statement);
Shape *infer_collection_shape(Checker *checker, Expression *literal);
void check_map_index(Checker *checker, Expression *expression);
ValueType check_map_membership(Checker *checker, Expression *call);
void check_statement_safely(Checker *checker, Statement *statement);
void check_store(Checker *checker, const Shape *target, Expression *value, const char *name);
bool is_one_character_text(const Expression *value);
void text_as_char(Expression *value);
bool rewrite_package_call(Checker *checker, Expression *call);
bool rewrite_array_method(Checker *checker, Expression *call);
bool rewrite_struct_method(Checker *checker, Expression *call);
bool rewrite_end_element(Expression *expression);
void store_text_as_char(const Shape *target, Expression *value);
ValueType check_expression(Checker *checker, Expression *expression);
ValueType check_any_expression(Checker *checker, Expression *expression);
ValueType check_call(Checker *checker, Expression *call);
ValueType check_slice(Checker *checker, Expression *call);
ValueType check_append(Checker *checker, Expression *call);
ValueType check_slice_literal(Checker *checker, Expression *list);
ValueType check_shrink_array(Checker *checker, Expression *call);
ValueType check_shrink_string(Checker *checker, Expression *call);
ValueType check_clone(Checker *checker, Expression *call);
Shape *clone_shape(const Shape *source);
typedef struct {
    const char **names;
    Shape **shapes;
    int count;
} TypeSubst;
Shape *substitute_shape(const TypeSubst *subst, const Shape *source);
Function *clone_function_ast(const Function *source, const char *name, Shape **param_shapes);
Function *clone_function_subst(const Function *source, const char *name, const TypeSubst *subst, Shape **param_shapes);
Function *specialize_generic_function(Checker *checker, Function *tmpl, Expression *call);
void instantiate_generic_struct(const Program *program, Shape *shape);
void append_shape_tag(void *buf, const Shape *shape);
Shape *inferred_parameter_shape(const Expression *arg);
void unify_type_params(const TypeSubst *subst, const Shape *pattern, const Shape *actual, const Expression *arg);
ValueType check_try(Checker *checker, Expression *expression);
ValueType check_func_literal(Checker *checker, Expression *expression);
bool bind_closure_declaration(Checker *checker, Statement *statement, Expression *literal);
bool rewrite_closure_call(Checker *checker, Expression *call);
Function *text_helper_function(Program *program, const char *name);
Function *panic_helper_function(Program *program, const char *name);
Function *go_helper_function(Program *program, const char *name);
bool hoist_owned_temporary(Checker *checker, Expression *value);
ValueType lower_format_value(Checker *checker, Expression *expression);
Function *find_function(const Program *program, const char *name);
StructType *find_struct(const Program *program, const char *name);
GlobalVariable *find_global(const Program *program, const char *name);
bool check_dll_main(const Program *program);

void scopes_push(Scopes *scopes);
void scopes_pop(Scopes *scopes);
void scopes_rewind(Scopes *scopes, int entries);
ScopeName *scopes_name(const Scopes *scopes, const char *name);
Symbol *scopes_declare(Scopes *scopes, const char *name, const Shape *shape, SymbolKind kind, int line, int column, int index);
Symbol *scopes_lookup(const Scopes *scopes, const char *name, int line, int column);
Symbol *scopes_find(const Scopes *scopes, const char *name);
Shape *function_shape(const Function *function, int line, int column);
bool is_address_value(ValueType type);

void check_condition(Checker *checker, Expression *condition, const char *context);

bool literal_fits(const Expression *value, ValueType target);
bool can_store(ValueType target, const Expression *value);
bool can_store_shape(const Shape *target, const Expression *value);
ValueType check_address(Checker *checker, Expression *expression);
ValueType check_deref(Checker *checker, Expression *expression);
ValueType check_new(Checker *checker, Expression *expression);
ValueType check_sizeof(Checker *checker, Expression *expression);
bool pointers_compatible(const Expression *left, const Expression *right);
ValueType operation_type(const Expression *left, const Expression *right, int line, int column, const char *operator);
ValueType promoted_type(ValueType type);
void check_switch(Checker *checker, Statement *statement);
const EnumType *find_enum(const Program *program, const char *name);
void check_enums(Program *program);
void declare_globals(Program *program);
void separate_prototypes(Program *program);
void check_prototypes(const Program *program);
Expression *fold_constant(const Expression *expression, TargetCPU cpu);
const Expression *try_fold_integer(const Expression *expression);
const Expression *constant_value(Checker *checker, const Shape *shape, Expression *initial, const char *name);
void resolve_global_constant(Program *program, GlobalVariable *variable);
void resolve_count(Checker *checker, Shape *shape);
