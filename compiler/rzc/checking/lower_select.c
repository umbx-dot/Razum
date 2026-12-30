#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static Expression *sn(const char *n, int l, int c) { Expression *e = new_expression(EXPRESSION_NAME, l, c); e->name.name = n; return e; }
static Expression *si(int64_t v, ValueType t, int l, int c) { Expression *e = new_expression(EXPRESSION_INT, l, c); e->int_literal.value = v; e->int_literal.literal_type = t; return e; }
static Expression *sb(Operator op, Expression *a, Expression *b, int l, int c) { Expression *e = new_expression(EXPRESSION_BINARY, l, c); e->binary.operator = op; e->binary.left = a; e->binary.right = b; return e; }
static Expression *su(ExpressionKind k, Operator op, Expression *x, int l, int c) { Expression *e = new_expression(k, l, c); e->unary.operator = op; e->unary.operand = x; return e; }
static Expression *sf(Expression *base, const char *m, int l, int c) { Expression *e = new_expression(EXPRESSION_FIELD, l, c); e->field.base = base; e->field.name = m; return e; }
static Expression *sc(const char *fn, Expression *a, Expression *b, Expression *d, int l, int c) {
    Expression *e = new_expression(EXPRESSION_CALL, l, c); e->call.name = fn;
    if (a != NULL) { arena_list_push(&e->call.arguments, a); }
    if (b != NULL) { arena_list_push(&e->call.arguments, b); }
    if (d != NULL) { arena_list_push(&e->call.arguments, d); }
    return e;
}
static Expression *sm(Expression *base, const char *m, Expression *arg, int l, int c) {
    Expression *e = new_expression(EXPRESSION_CALL, l, c); e->call.callee = sf(base, m, l, c);
    if (arg != NULL) { arena_list_push(&e->call.arguments, arg); }
    return e;
}
static Statement *sd(const char *n, Shape *sh, Expression *init, int l, int c) {
    Statement *s = new_statement(STATEMENT_DECLARATION, l, c); s->declaration.name = n; s->declaration.shape = sh; s->declaration.type = sh != NULL ? sh->kind : TYPE_UNKNOWN; s->declaration.inferred = sh == NULL; s->declaration.initial = init; return s;
}
static Statement *sa(const char *n, Expression *v, int l, int c) {
    Statement *s = new_statement(STATEMENT_ASSIGNMENT, l, c); s->assignment.target = sn(n, l, c); s->assignment.operator = OP_ASSIGN; s->assignment.value = v; return s;
}
static Statement *sif(Expression *cond, Statement *tb, Statement *eb, int l, int c) {
    Statement *s = new_statement(STATEMENT_IF, l, c); s->if_statement.condition = cond; s->if_statement.then_branch = tb; s->if_statement.else_branch = eb; return s;
}
static Statement *scs(Expression *call, int l, int c) { Statement *s = new_statement(STATEMENT_CALL, l, c); s->call = call; return s; }
static Statement *smb(const char *v, const char *ok, Expression *call, int l, int c) {
    Statement *s = new_statement(STATEMENT_MULTI_BIND, l, c); s->multi_bind.is_declare = true; arena_list_push(&s->multi_bind.targets, (void *)v); arena_list_push(&s->multi_bind.targets, (void *)ok); s->multi_bind.call = call; return s;
}
static const char *stmp(Checker *checker, const char *p) { char buf[40]; snprintf(buf, sizeof buf, "@sel_%s_%d", p, checker->temp_counter++); return arena_copy_text(buf, strlen(buf)); }
static const StructType *sstruct(const Shape *sh) { if (sh == NULL) { return NULL; } return sh->kind == TYPE_STRUCT ? sh->structure : (sh->kind == TYPE_POINTER && sh->element != NULL && sh->element->kind == TYPE_STRUCT) ? sh->element->structure : NULL; }
static bool sischan(const Shape *sh) { const StructType *st = sstruct(sh); return st != NULL && st->name != NULL && strcmp(st->name, "Channel") == 0; }
static Function *sfindm(const Program *p, const StructType *st, const char *m) { if (st == NULL || st->name == NULL || m == NULL) { return NULL; } char buf[256]; snprintf(buf, sizeof buf, "%s__%s", st->name, m); return find_function(p, buf); }
static const char *spick(const Program *p, const StructType *st, bool recv) {
    static const char *const rn[] = {"TryRecv", "try_recv", "Recv", "recv", "receive", NULL}, *const sn[] = {"TrySend", "try_send", "Send", "send", NULL};
    for (int i = 0; (recv ? rn : sn)[i] != NULL; i++) { if (sfindm(p, st, (recv ? rn : sn)[i]) != NULL) { return (recv ? rn : sn)[i]; } }
    return NULL;
}
static void sreq(Program *p, const char *name) { Function *f = find_function(p, name); if (f != NULL) { enqueue_library_check(p, f); } }
static bool sstd_recv(Checker *checker, PointerList *blk, Expression *ch, const char **val, const char *ok, int l, int c) {
    *val = stmp(checker, "v");
    arena_list_push(blk, sd(*val, new_shape(TYPE_LONG, l, c), si(0, TYPE_LONG, l, c), l, c));
    Expression *addr = su(EXPRESSION_ADDRESS, OP_ASSIGN, sn(*val, l, c), l, c);
    if (find_function(checker->program, "channel_try_receive") != NULL) {
        sreq(checker->program, "channel_try_receive");
        arena_list_push(blk, sd(ok, new_shape(TYPE_BOOL, l, c), sc("channel_try_receive", ch, addr, NULL, l, c), l, c));
    } else {
        sreq(checker->program, "channel_receive_timeout");
        Expression *call = sc("channel_receive_timeout", ch, addr, si(0, TYPE_UINT, l, c), l, c);
        Expression *zero = si(0, TYPE_INT, l, c);
        const EnumType *en = find_enum(checker->program, "ChannelResult");
        if (en != NULL && en->shape != NULL) {
            Expression *cast = new_expression(EXPRESSION_CAST, l, c); cast->cast.shape = clone_shape(en->shape); cast->cast.target = en->shape->kind; cast->cast.operand = zero; zero = cast;
        }
        arena_list_push(blk, sd(ok, new_shape(TYPE_BOOL, l, c), sb(OP_EQUAL, call, zero, l, c), l, c));
    }
    return true;
}
static void sstd_send(Checker *checker, PointerList *blk, Expression *ch, Expression *sv, const char *ok, int l, int c) {
    if (find_function(checker->program, "channel_try_send") != NULL) {
        sreq(checker->program, "channel_try_send");
        arena_list_push(blk, sd(ok, new_shape(TYPE_BOOL, l, c), sc("channel_try_send", ch, sv, NULL, l, c), l, c));
        return;
    }
    sreq(checker->program, "channel_ring_try_send"); sreq(checker->program, "AcquireSRWLockExclusive");
    sreq(checker->program, "ReleaseSRWLockExclusive"); sreq(checker->program, "channel_put"); sreq(checker->program, "channel_signal");
    const char *cp = stmp(checker, "ch"), *vp = stmp(checker, "sv");
    arena_list_push(blk, sd(cp, NULL, ch, l, c)); arena_list_push(blk, sd(vp, new_shape(TYPE_LONG, l, c), sv, l, c));
    arena_list_push(blk, sd(ok, new_shape(TYPE_BOOL, l, c), si(0, TYPE_BOOL, l, c), l, c));
    Statement *ring = new_statement(STATEMENT_BLOCK, l, c);
    arena_list_push(&ring->block, sa(ok, sb(OP_GREATER, sc("channel_ring_try_send", sn(cp, l, c), sn(vp, l, c), si(0, TYPE_BOOL, l, c), l, c), si(0, TYPE_INT, l, c), l, c), l, c));
    Statement *lk = new_statement(STATEMENT_BLOCK, l, c);
    arena_list_push(&lk->block, scs(sc("AcquireSRWLockExclusive", su(EXPRESSION_ADDRESS, OP_ASSIGN, sf(sn(cp, l, c), "lock", l, c), l, c), NULL, NULL, l, c), l, c));
    Expression *room = sb(OP_AND, sb(OP_AND, su(EXPRESSION_UNARY, OP_NOT, sf(sn(cp, l, c), "closed", l, c), l, c), sb(OP_LESS, sf(sn(cp, l, c), "count", l, c), sf(sn(cp, l, c), "capacity", l, c), l, c), l, c), sb(OP_OR, su(EXPRESSION_UNARY, OP_NOT, sf(sn(cp, l, c), "unbuffered", l, c), l, c), sb(OP_EQUAL, sf(sn(cp, l, c), "count", l, c), si(0, TYPE_INT, l, c), l, c), l, c), l, c);
    arena_list_push(&lk->block, sa(ok, room, l, c));
    Statement *pb = new_statement(STATEMENT_BLOCK, l, c); arena_list_push(&pb->block, scs(sc("channel_put", sn(cp, l, c), sn(vp, l, c), NULL, l, c), l, c));
    arena_list_push(&lk->block, sif(sn(ok, l, c), pb, NULL, l, c));
    arena_list_push(&lk->block, scs(sc("ReleaseSRWLockExclusive", su(EXPRESSION_ADDRESS, OP_ASSIGN, sf(sn(cp, l, c), "lock", l, c), l, c), NULL, NULL, l, c), l, c));
    Statement *sbk = new_statement(STATEMENT_BLOCK, l, c); arena_list_push(&sbk->block, scs(sc("channel_signal", NULL, NULL, NULL, l, c), l, c));
    arena_list_push(&lk->block, sif(sn(ok, l, c), sbk, NULL, l, c));
    arena_list_push(blk, sif(sf(sn(cp, l, c), "ring", l, c), ring, lk, l, c));
}
static Statement *scase(Checker *checker, const SwitchCase *swc, const char *done) {
    int l = swc->line, c = swc->column;
    Statement *att = new_statement(STATEMENT_BLOCK, l, c);
    const char *ok = stmp(checker, "ok"), *val = NULL; bool bind = false;
    Expression *expr = LIST_AT(swc->values, Expression, 0);
    if (swc->is_select_recv) {
        check_expression(checker, expr);
        if (sischan(expr->shape)) { bind = sstd_recv(checker, &att->block, expr, &val, ok, l, c); }
        else {
            const StructType *st = sstruct(expr->shape); const char *m = spick(checker->program, st, true);
            if (m == NULL) { compile_error(l, c, "channel receive in select needs TryRecv or Recv method"); }
            Expression *call = sm(expr, m, NULL, l, c);
            if (sfindm(checker->program, st, m)->extra_returns == 1) { val = stmp(checker, "v"); arena_list_push(&att->block, smb(val, ok, call, l, c)); bind = true; }
            else { arena_list_push(&att->block, sd(ok, new_shape(TYPE_BOOL, l, c), call, l, c)); }
        }
    } else if (swc->is_select_send) {
        Expression *sv = LIST_AT(swc->values, Expression, 1); check_expression(checker, expr);
        if (sischan(expr->shape)) { sstd_send(checker, &att->block, expr, sv, ok, l, c); }
        else {
            const StructType *st = sstruct(expr->shape); const char *m = spick(checker->program, st, false);
            if (m == NULL) { compile_error(l, c, "channel send in select needs TrySend or Send method"); }
            arena_list_push(&att->block, sd(ok, new_shape(TYPE_BOOL, l, c), sm(expr, m, sv, l, c), l, c));
        }
    } else {
        Function *fn = NULL; bool hit = false;
        if (expr->kind == EXPRESSION_CALL && expr->call.callee != NULL && expr->call.callee->kind == EXPRESSION_FIELD) {
            Expression *base = expr->call.callee->field.base; const char *m = expr->call.callee->field.name;
            check_expression(checker, base);
            bool is_r = !strcmp(m, "TryRecv") || !strcmp(m, "try_recv") || !strcmp(m, "Recv") || !strcmp(m, "recv") || !strcmp(m, "receive");
            bool is_s = !strcmp(m, "TrySend") || !strcmp(m, "try_send") || !strcmp(m, "Send") || !strcmp(m, "send");
            if (sischan(base->shape) && is_r) { bind = hit = sstd_recv(checker, &att->block, base, &val, ok, l, c); }
            else if (sischan(base->shape) && is_s) {
                if (expr->call.arguments.count != 1) { compile_error(l, c, "channel send in select needs one value argument"); }
                sstd_send(checker, &att->block, base, LIST_AT(expr->call.arguments, Expression, 0), ok, l, c); hit = true;
            } else {
                const StructType *st = sstruct(base->shape);
                if (!strcmp(m, "Recv") && sfindm(checker->program, st, "TryRecv") != NULL) { expr->call.callee->field.name = "TryRecv"; }
                else if (!strcmp(m, "Send") && sfindm(checker->program, st, "TrySend") != NULL) { expr->call.callee->field.name = "TrySend"; }
                else if (!strcmp(m, "receive") && sfindm(checker->program, st, "try_recv") != NULL) { expr->call.callee->field.name = "try_recv"; }
                else if (!strcmp(m, "send") && sfindm(checker->program, st, "try_send") != NULL) { expr->call.callee->field.name = "try_send"; }
                fn = sfindm(checker->program, st, expr->call.callee->field.name);
            }
        } else if (expr->kind == EXPRESSION_CALL && expr->call.callee == NULL && expr->call.name != NULL) { fn = find_function(checker->program, expr->call.name); }
        if (!hit && ((fn != NULL && fn->extra_returns == 1) || swc->select_ok != NULL)) { val = stmp(checker, "v"); arena_list_push(&att->block, smb(val, ok, expr, l, c)); bind = true; }
        else if (!hit) { arena_list_push(&att->block, sd(ok, new_shape(TYPE_BOOL, l, c), expr, l, c)); }
    }
    Statement *taken = new_statement(STATEMENT_BLOCK, l, c);
    arena_list_push(&taken->block, sa(done, si(1, TYPE_BOOL, l, c), l, c));
    if (swc->select_var != NULL && strcmp(swc->select_var, "_") != 0) { arena_list_push(&taken->block, sd(swc->select_var, NULL, sn(bind ? val : ok, l, c), l, c)); }
    if (swc->select_ok != NULL && strcmp(swc->select_ok, "_") != 0) { arena_list_push(&taken->block, sd(swc->select_ok, new_shape(TYPE_BOOL, l, c), sn(ok, l, c), l, c)); }
    for (int i = 0; i < swc->body->block.count; i++) { arena_list_push(&taken->block, swc->body->block.items[i]); }
    arena_list_push(&att->block, sif(sn(ok, l, c), taken, NULL, l, c));
    return att;
}
void lower_select(Checker *checker, Statement *statement) {
    int l = statement->line, c = statement->column; PointerList active = {0}; SwitchCase *def = NULL;
    for (int i = 0; i < statement->switch_statement.cases.count; i++) {
        SwitchCase *swc = LIST_AT(statement->switch_statement.cases, SwitchCase, i);
        if (swc->is_default) { if (def != NULL) { compile_error(swc->line, swc->column, "a select has at most one default"); } def = swc; }
        else { arena_list_push(&active, swc); }
    }
    bool has_yield = find_function(checker->program, "coro_yield") != NULL;
    if (active.count == 0) {
        if (def != NULL) { *statement = *def->body; }
        else {
            Statement *loop = new_statement(STATEMENT_FOR, l, c); loop->for_statement.body = new_statement(STATEMENT_BLOCK, l, c);
            if (has_yield) { arena_list_push(&loop->for_statement.body->block, scs(sc("coro_yield", NULL, NULL, NULL, l, c), l, c)); }
            *statement = *loop;
        }
        check_statement(checker, statement); return;
    }
    const char *done = stmp(checker, "done"), *start = stmp(checker, "start"), *step = stmp(checker, "step"), *idx = stmp(checker, "idx");
    Statement *root = new_statement(STATEMENT_BLOCK, l, c);
    arena_list_push(&root->block, sd(done, new_shape(TYPE_BOOL, l, c), si(0, TYPE_BOOL, l, c), l, c));
    Expression *sinit = si(0, TYPE_LONG, l, c);
    if (find_global(checker->program, "channel_signals") != NULL && find_function(checker->program, "atomic_add") != NULL) {
        sinit = sb(OP_REMAINDER, sb(OP_BIT_AND, sc("atomic_add", su(EXPRESSION_ADDRESS, OP_ASSIGN, sf(sn("channel_signals", l, c), "turn", l, c), l, c), si(1, TYPE_LONG, l, c), NULL, l, c), si(2147483647, TYPE_LONG, l, c), l, c), si(active.count, TYPE_LONG, l, c), l, c);
    }
    arena_list_push(&root->block, sd(start, new_shape(TYPE_LONG, l, c), sinit, l, c));
    Statement *pass = new_statement(STATEMENT_FOR, l, c);
    pass->for_statement.initial = sd(step, new_shape(TYPE_LONG, l, c), si(0, TYPE_LONG, l, c), l, c);
    pass->for_statement.condition = sb(OP_AND, sb(OP_LESS, sn(step, l, c), si(active.count, TYPE_LONG, l, c), l, c), su(EXPRESSION_UNARY, OP_NOT, sn(done, l, c), l, c), l, c);
    pass->for_statement.step = new_statement(STATEMENT_INCREMENT, l, c); pass->for_statement.step->increment.target = sn(step, l, c); pass->for_statement.step->increment.is_increment = true;
    pass->for_statement.body = new_statement(STATEMENT_BLOCK, l, c);
    arena_list_push(&pass->for_statement.body->block, sd(idx, new_shape(TYPE_LONG, l, c), sb(OP_REMAINDER, sb(OP_ADD, sn(start, l, c), sn(step, l, c), l, c), si(active.count, TYPE_LONG, l, c), l, c), l, c));
    Statement *chain = NULL;
    for (int i = active.count - 1; i >= 0; i--) { chain = sif(sb(OP_EQUAL, sn(idx, l, c), si(i, TYPE_LONG, l, c), l, c), scase(checker, LIST_AT(active, SwitchCase, i), done), chain, l, c); }
    arena_list_push(&pass->for_statement.body->block, chain);
    if (def != NULL) { arena_list_push(&root->block, pass); arena_list_push(&root->block, sif(su(EXPRESSION_UNARY, OP_NOT, sn(done, l, c), l, c), def->body, NULL, l, c)); }
    else {
        Statement *outer = new_statement(STATEMENT_WHILE, l, c); outer->while_statement.condition = su(EXPRESSION_UNARY, OP_NOT, sn(done, l, c), l, c); outer->while_statement.body = new_statement(STATEMENT_BLOCK, l, c);
        arena_list_push(&outer->while_statement.body->block, pass);
        if (has_yield) { Statement *yb = new_statement(STATEMENT_BLOCK, l, c); arena_list_push(&yb->block, scs(sc("coro_yield", NULL, NULL, NULL, l, c), l, c)); arena_list_push(&outer->while_statement.body->block, sif(su(EXPRESSION_UNARY, OP_NOT, sn(done, l, c), l, c), yb, NULL, l, c)); }
        arena_list_push(&root->block, outer);
    }
    *statement = *root; check_statement(checker, statement);
}
