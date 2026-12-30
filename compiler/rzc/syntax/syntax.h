#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/list.h"
#include "common/target.h"

typedef enum {
    TYPE_UNKNOWN,
    TYPE_VOID,
    TYPE_BOOL,
    TYPE_CHAR,
    TYPE_BYTE,
    TYPE_SBYTE,
    TYPE_SHORT,
    TYPE_USHORT,
    TYPE_INT,
    TYPE_UINT,
    TYPE_LONG,
    TYPE_ULONG,
    TYPE_FLOAT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_POINTER,
    TYPE_FUNCTION,
    TYPE_ARRAY,
    TYPE_STRUCT,
    TYPE_COUNT,
} ValueType;

typedef enum {
    KIND_NONE,
    KIND_BOOL,
    KIND_INTEGER,
    KIND_FLOATING,
    KIND_STRING,
    KIND_POINTER,
    KIND_AGGREGATE,
} TypeKind;

typedef struct {
    const char *name;
    const char *with_article;
    int size;
    TypeKind kind;
    bool is_signed;
} TypeInfo;

typedef enum {
    OP_ASSIGN,
    OP_ADD,
    OP_SUBTRACT,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_REMAINDER,
    OP_EQUAL,
    OP_NOT_EQUAL,
    OP_LESS,
    OP_LESS_EQUAL,
    OP_GREATER,
    OP_GREATER_EQUAL,
    OP_AND,
    OP_OR,
    OP_NEGATE,
    OP_NOT,
    OP_BIT_AND,
    OP_BIT_OR,
    OP_BIT_XOR,
    OP_SHIFT_LEFT,
    OP_SHIFT_RIGHT,
    OP_BIT_NOT,
} Operator;

typedef struct StructType StructType;
typedef struct Shape Shape;
typedef struct EnumType EnumType;
typedef struct InterfaceType InterfaceType;
struct Expression;
struct GlobalVariable;

typedef enum {
    POINTER_RAW,
    POINTER_OWNED,
    POINTER_SHARED,
    POINTER_EXCLUSIVE,
} PointerMode;

struct Shape {
    ValueType kind;
    PointerMode pointer_mode;
    const Shape *element;
    int count;
    const char *struct_name;
    StructType *structure;
    PointerList parameters;
    const Shape *result;
    const EnumType *enumeration;
    const PointerList *map_keys;
    struct Expression *count_expression;
    int line;
    int column;
    bool nullable;
    PointerList type_args;
};

enum { OWNED_STRING_COUNT = -2 };

static inline PointerMode pointer_mode(const Shape *shape) {
    return shape != NULL ? shape->pointer_mode : POINTER_RAW;
}

static inline bool managed_array(const Shape *shape) {
    return shape != NULL && shape->kind == TYPE_ARRAY && shape->pointer_mode != POINTER_RAW;
}

static inline bool owned_string(const Shape *shape) {
    return shape != NULL && shape->kind == TYPE_ARRAY && shape->pointer_mode == POINTER_OWNED &&
           shape->count == OWNED_STRING_COUNT && shape->element != NULL && shape->element->kind == TYPE_CHAR;
}

typedef struct {
    const char *name;
    int64_t value;
    PointerList payload_shapes;
    int line;
    int column;
} EnumMember;

typedef struct {
    struct CheckNameSlot *items;
    int64_t capacity;
} DeclarationIndex;

struct EnumType {
    const char *name;
    PointerList members;
    DeclarationIndex member_names;
    Shape *shape;
    StructType *record;
    PointerList type_params;
    PointerList generic_args;
    const char *generic_base;
    bool is_tagged;
    bool is_generic;
    int line;
    int column;
    const char *source_path;
};

typedef struct {
    const char *name;
    Shape *shape;
    int offset;
    int line;
    int column;
} Field;

typedef enum {
    LAYOUT_PENDING,
    LAYOUT_RUNNING,
    LAYOUT_DONE,
} LayoutState;

struct StructType {
    const char *name;
    PointerList fields;
    int size;
    int alignment;
    int line;
    int column;
    const char *source_path;
    LayoutState layout;
    bool has_owned_fields;
    bool plain;
    DeclarationIndex field_names;
    bool is_library;
    bool layout_pinned;
    PointerList type_params;
    bool is_generic;
    const char *generic_base;
    PointerList generic_args;
    const InterfaceType *interface_type;
    const EnumType *tagged_enum;
    int type_id;
};

typedef struct {
    const char *name;
    PointerList parameters;
    Shape *return_shape;
    PointerList extra_return_shapes;
    int line;
    int column;
} InterfaceMethod;

struct InterfaceType {
    const char *name;
    PointerList methods;
    PointerList embeds;
    PointerList implementors;
    PointerList sub_interfaces;
    StructType *record;
    int line;
    int column;
    const char *source_path;
    bool is_library;
    bool checked;
};

static inline bool is_interface_shape(const Shape *shape) {
    return shape != NULL && shape->kind == TYPE_STRUCT && shape->structure != NULL &&
           shape->structure->interface_type != NULL;
}

static inline bool is_tagged_enum_shape(const Shape *shape) {
    return shape != NULL && shape->kind == TYPE_STRUCT && shape->structure != NULL &&
           shape->structure->tagged_enum != NULL;
}

static inline bool owned_record(const Shape *shape) {
    return shape != NULL && shape->kind == TYPE_STRUCT && shape->structure != NULL && shape->structure->has_owned_fields;
}

static inline bool owns_storage(const Shape *shape) {
    return pointer_mode(shape) == POINTER_OWNED || owned_record(shape);
}

typedef enum {
    SYMBOL_GLOBAL,
    SYMBOL_LOCAL,
    SYMBOL_PARAMETER,
} SymbolKind;

typedef struct Symbol {
    SymbolKind kind;
    ValueType type;
    const Shape *shape;
    const char *label;
    const char *length_label;
    int index;
    int size;
    int scope_depth;
    int parameter_number;
    int owner_index;
    int last_loan_use;
    bool is_reference;
    bool is_used;
    bool is_multi_return;
    bool is_dead;
    bool address_taken;
    bool reference_exposed;
    bool is_const;
    bool is_readonly;
    bool inferred_storage;
    bool compact_integer;
    const struct Expression *constant;
    struct GlobalVariable *global;
    const char *register_name;
    uint64_t loop_uses;
    const char *name;
    int line;
    int column;
    const char *stack_buf_label;
    int stack_buf_size;
} Symbol;

typedef struct Function Function;

typedef enum {
    EXPRESSION_INT,
    EXPRESSION_DOUBLE,
    EXPRESSION_STRING,
    EXPRESSION_NAME,
    EXPRESSION_CALL,
    EXPRESSION_UNARY,
    EXPRESSION_BINARY,
    EXPRESSION_CAST,
    EXPRESSION_INDEX,
    EXPRESSION_FIELD,
    EXPRESSION_LIST,
    EXPRESSION_CONDITIONAL,
    EXPRESSION_DEREF,
    EXPRESSION_ADDRESS,
    EXPRESSION_NEW,
    EXPRESSION_SIZEOF,
    EXPRESSION_FUNCTION,
    EXPRESSION_TYPE_ASSERT,
} ExpressionKind;

typedef struct Expression Expression;

struct Expression {
    ExpressionKind kind;
    int line;
    int column;
    ValueType type;
    const Shape *shape;
    bool is_format;
    bool is_multi_out_arg;
    bool is_try;
    bool is_func_literal;
    const PointerList *literal_keys;
    const PointerList *named_fields;
    union {
        struct {
            int64_t value;
            bool too_large;
            ValueType literal_type;
            bool from_constant;
        } int_literal;
        double double_literal;
        struct {
            const char *bytes;
            size_t length;
        } string;
        struct {
            const char *name;
            Symbol *symbol;
            bool moves_owner;
        } name;
        struct {
            const char *name;
            PointerList arguments;
            Function *target;
            bool is_free;
            bool is_print;
            bool is_slice;
            bool is_append;
            bool is_print_sequence;
            const PointerList *map_keys;
            bool map_membership;
            bool shrinks_array;
            Expression *callee;
            PointerList type_args;
        } call;
        struct {
            Operator operator;
            Expression *operand;
        } unary;
        struct {
            Operator operator;
            ValueType operation;
            Expression *left;
            Expression *right;
        } binary;
        struct {
            ValueType target;
            Expression *operand;
            Shape *shape;
        } cast;
        struct {
            Shape *element;
            Expression *count;
            bool checked;
            const Symbol *stack_symbol;
        } allocation;
        Shape *size_of;
        struct {
            Expression *base;
            Expression *index;
            bool needs_bounds_check;
            bool map_index_lowered;
        } index;
        struct {
            Expression *base;
            const char *name;
            const Field *field;
            bool is_length;
        } field;
        PointerList list;
        Function *function_value;
        struct {
            Expression *condition;
            Expression *when_true;
            Expression *when_false;
        } conditional;
        struct {
            Expression *operand;
            Shape *target;
        } type_assert;
    };
};

typedef enum {
    STATEMENT_BLOCK,
    STATEMENT_DECLARATION,
    STATEMENT_ASSIGNMENT,
    STATEMENT_INCREMENT,
    STATEMENT_IF,
    STATEMENT_WHILE,
    STATEMENT_FOR,
    STATEMENT_RETURN,
    STATEMENT_BREAK,
    STATEMENT_CONTINUE,
    STATEMENT_CALL,
    STATEMENT_ASM,
    STATEMENT_DO,
    STATEMENT_SWITCH,
    STATEMENT_DEFER,
    STATEMENT_MULTI_BIND,
    STATEMENT_GO,
} StatementKind;

typedef struct {
    PointerList values;
    struct Statement *body;
    bool is_default;
    bool is_select_recv;
    bool is_select_send;
    const char *select_var;
    const char *select_ok;
    const char *match_enum_name;
    const char *match_variant;
    PointerList match_bindings;
    int line;
    int column;
} SwitchCase;

typedef struct Statement Statement;

typedef struct OwnerDrop OwnerDrop;
struct OwnerDrop {
    const Symbol *symbol;
    const OwnerDrop *next;
};

struct Statement {
    StatementKind kind;
    int line;
    int column;
    bool replaces_owner;
    bool is_unsafe;
    const OwnerDrop *owner_drops;
    PointerList extra_return_values;
    union {
        PointerList block;
        struct {
            ValueType type;
            Shape *shape;
            const char *name;
            Expression *initial;
            Symbol *symbol;
            bool is_const;
            bool inferred;
            bool is_readonly;
            bool array_view;
        } declaration;
        struct {
            Expression *target;
            Operator operator;
            Expression *value;
        } assignment;
        struct {
            Expression *target;
            bool is_increment;
        } increment;
        struct {
            Expression *condition;
            Statement *then_branch;
            Statement *else_branch;
        } if_statement;
        struct {
            Expression *condition;
            Statement *body;
        } while_statement;
        struct {
            Statement *initial;
            Expression *condition;
            Statement *step;
            Statement *body;
            Expression *iterable;
            const char *element_name;
            const char *index_name;
        } for_statement;
        struct {
            Expression *value;
            PointerList cases;
            bool is_select;
            bool is_match;
            bool is_exhaustive;
        } switch_statement;
        struct {
            PointerList targets;
            Expression *call;
            bool is_declare;
        } multi_bind;
        struct {
            Expression *call;
            PointerList parameters;
            Statement *body;
            PointerList arguments;
            bool os_thread;
            bool is_scope;
        } go_statement;
        Expression *return_value;
        Expression *call;
        const char *asm_text;
        Statement *defer_body;
    };
};

typedef struct {
    ValueType type;
    Shape *shape;
    const char *name;
    int line;
    int column;
    Symbol *symbol;
} Parameter;

typedef enum {
    RESULT_EXPLICIT,
    RESULT_PENDING,
    RESULT_INFERRED_BODY,
    RESULT_RESOLVED,
    RESULT_MAIN,
} FunctionResult;

struct Function {
    ValueType return_type;
    Shape *return_shape;
    FunctionResult result;
    int borrow_source;
    int return_position;
    const char *name;
    PointerList parameters;
    PointerList requires_clauses;
    PointerList ensures_clauses;
    Statement *body;
    int line;
    int column;
    PointerList locals;
    PointerList declared;
    struct ReferenceSummary *reference_summary;
    int end_line;
    const char *source_path;
    const char *source_text;
    bool is_library;
    bool is_used;
    bool is_referenced;
    const char *extern_dll;
    bool is_exported;
    bool address_taken;
    bool is_prototype;
    bool uses_free;
    bool uses_new;
    bool checked_memory;
    bool managed_signature;
    bool has_managed_values;
    bool is_generic;
    bool body_checked;
    bool check_queued;
    bool is_go_entry;
    int extra_returns;
    Shape *sret_shape;
    PointerList type_params;
};

typedef struct GlobalVariable {
    ValueType type;
    bool declaration_checked;
    Shape *shape;
    const char *name;
    Expression *initial;
    int line;
    int column;
    Symbol *symbol;
    const char *source_path;
    int string_index;
    bool is_library;
    bool is_const;
    bool is_exported;
    int constant_state;
} GlobalVariable;

typedef struct {
    const char *name;
    int line;
    int column;
    const char *source_path;
    const char *resolved_prefix;
    bool is_used;
} Import;

struct DeclarationNames;

typedef struct Program Program;

struct Program {
    PointerList imports;
    PointerList structs;
    PointerList interfaces;
    PointerList enums;
    PointerList tagged_enums;
    PointerList globals;
    PointerList constants;
    PointerList functions;
    PointerList prototypes;
    PointerList pending_checks;
    const struct DeclarationNames *declaration_names;
    Program *text_helpers;
    Program *panic_helpers;
    Program *go_helpers;
    PointerList helper_units;
    int go_counter;
    int next_type_id;
    const char *main_path;
    bool is_window_program;
    bool signatures_ready;
    bool uses_os_args;
    bool uses_fmt;
    bool uses_stdio;
    bool optimize;
    bool zen3;
    bool native_stdio;
    bool arm64_sync_output;
    bool native_text;
    Target target;
    TargetCPU cpu;
};

Expression *new_expression(ExpressionKind kind, int line, int column);
const char *linux_text_replacement(const Function *function);
Statement *new_statement(StatementKind kind, int line, int column);
Shape *new_shape(ValueType kind, int line, int column);
int shape_size(const Shape *shape);
int shape_alignment(const Shape *shape);
bool same_shape(const Shape *left, const Shape *right);
const char *describe_shape(const Shape *shape);
bool is_aggregate(ValueType type);
const TypeInfo *type_info(ValueType type);
ValueType type_from_name(const char *name);
const char *type_name(ValueType type);
const char *type_with_article(ValueType type);
bool is_integer(ValueType type);
bool is_floating(ValueType type);
bool is_numeric(ValueType type);
bool widens(ValueType source, ValueType target);
const char *operator_text(Operator operator);
