#pragma once

#include "checking/checking.h"

enum { OWNER_LIVE = 1, OWNER_MOVED = 2 };

typedef struct {
    unsigned char *values;
    bool reachable;
} OwnerState;

typedef struct {
    OwnerState normal;
    OwnerState broken;
    OwnerState continued;
} OwnerFlow;

typedef struct OwnerLoan OwnerLoan;
struct OwnerLoan {
    const Symbol *binding;
    const Symbol *root;
    PointerMode mode;
    const OwnerLoan *parent;
    const OwnerLoan *next;
};

typedef struct {
    Function *function;
    int count;
    bool report;
    bool unsafe_region;
    int top_level_statement;
    const OwnerDrop *locals;
    const OwnerDrop *break_base;
    const OwnerDrop *continue_base;
    const OwnerLoan *loans;
} Ownership;

OwnerState owner_copy(const Ownership *check, OwnerState state);
OwnerState owner_merge(const Ownership *check, OwnerState first, OwnerState second);
bool owner_same(const Ownership *check, OwnerState first, OwnerState second);
const OwnerDrop *owner_scope(Ownership *check, const Symbol *symbol);
const OwnerDrop *owner_drops(Ownership *check, OwnerState state, const OwnerDrop *base);
void owner_expression(Ownership *check, OwnerState state, Expression *value, bool write);
void owner_assignment(Ownership *check, OwnerState state, Statement *statement);
void owner_raw_expression(Ownership *check, OwnerState state, Expression *value);
bool owner_plain_shape(const Shape *shape);
bool owner_borrowable_shape(const Shape *shape);
void owner_transfer(Ownership *check, OwnerState state, Expression *value);
const OwnerLoan *owner_borrow(Ownership *check, OwnerState state, Expression *value, PointerMode mode, const Symbol *binding);
const OwnerLoan *owner_call(Ownership *check, OwnerState state, Expression *call, bool keep_borrow, const Symbol *binding);
void owner_pointer_access(Ownership *check, OwnerState state, Expression *value, bool write);
const Symbol *owner_record_origin(Ownership *check, OwnerState state, Expression *value, const OwnerLoan **through);
void owner_record_access(Ownership *check, OwnerState state, Expression *value, bool write);
void owner_read(Ownership *check, OwnerState state, const Symbol *symbol, const Expression *value);
void owner_access(Ownership *check, const Symbol *root, const OwnerLoan *through, PointerMode mode, const Expression *value);
const OwnerLoan *owner_find_loan(const Ownership *check, const Symbol *symbol);
OwnerFlow owner_statement(Ownership *check, OwnerState state, Statement *statement);
OwnerFlow owner_scoped_statement(Ownership *check, OwnerState state, Statement *statement);
OwnerFlow owner_loop(Ownership *check, OwnerState state, Statement *statement);
void check_ownership(Program *program);
void record_last_loan_uses(const Function *function);
