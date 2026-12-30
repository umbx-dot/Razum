#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static bool uses_direct_append(TargetCPU cpu) {
    return cpu == TARGET_CPU_X64 || cpu == TARGET_CPU_LOONG64 || cpu == TARGET_CPU_S390X ||
           cpu == TARGET_CPU_PPC64 || cpu == TARGET_CPU_PPC64LE ||
           cpu == TARGET_CPU_MIPS64 || cpu == TARGET_CPU_MIPS64LE ||
           cpu == TARGET_CPU_SPARC64 || cpu == TARGET_CPU_WASM64;
}

static Expression *mk_name(const char *name) { Expression *e = new_expression(EXPRESSION_NAME, 0, 1); e->name.name = name; return e; }
static Expression *mk_int(int64_t v) { Expression *e = new_expression(EXPRESSION_INT, 0, 1); e->int_literal.value = v; return e; }
static Expression *mk_idx(const char *arr, Expression *idx) { Expression *e = new_expression(EXPRESSION_INDEX, 0, 1); e->index.base = mk_name(arr); e->index.index = idx; return e; }
static Expression *mk_bin(Operator op, Expression *l, Expression *r) { Expression *e = new_expression(EXPRESSION_BINARY, 0, 1); e->binary.operator = op; e->binary.left = l; e->binary.right = r; return e; }
static Statement *mk_decl(const char *name, Shape *sh, ValueType t, Expression *init) {
    Statement *s = new_statement(STATEMENT_DECLARATION, 0, 1);
    s->declaration.name = name; s->declaration.shape = sh; s->declaration.type = t; s->declaration.initial = init;
    return s;
}

static Function *ensure_append_helper(Program *program, const Shape *element, int added, const char *src_text) {
    const char *desc = describe_shape(element);
    size_t nsz = strlen(desc) + 40;
    char *hname = arena_alloc(nsz);
    snprintf(hname, nsz, "__rz_append_%s_%d", desc, added);
    for (char *p = hname; *p != '\0'; p++) {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_')) {
            *p = '_';
        }
    }
    Function *existing = find_function(program, hname);
    if (existing != NULL) {
        return existing;
    }
    Shape *src_sh = new_shape(TYPE_ARRAY, 0, 1);
    src_sh->element = element;
    src_sh->count = -1;
    src_sh->pointer_mode = POINTER_SHARED;
    Shape *ret_sh = new_shape(TYPE_ARRAY, 0, 1);
    ret_sh->element = element;
    ret_sh->count = -1;
    ret_sh->pointer_mode = POINTER_OWNED;
    Function *fn = arena_alloc(sizeof *fn);
    *fn = (Function){
        .name = hname, .return_shape = ret_sh, .return_type = TYPE_ARRAY, .result = RESULT_EXPLICIT,
        .source_path = "<rzc>/append", .source_text = src_text != NULL ? src_text : "",
        .is_library = true, .has_managed_values = true, .managed_signature = true, .uses_new = true
    };
    Parameter *p0 = arena_alloc(sizeof *p0);
    *p0 = (Parameter){.name = "src", .shape = src_sh, .type = TYPE_ARRAY, .column = 1};
    arena_list_push(&fn->parameters, p0);
    for (int i = 0; i < added; i++) {
        char *pn = arena_alloc(16);
        snprintf(pn, 16, "v%d", i);
        Shape *ps = arena_alloc(sizeof *ps);
        *ps = *element;
        Parameter *pi = arena_alloc(sizeof *pi);
        *pi = (Parameter){.name = pn, .shape = ps, .type = element->kind, .column = 1};
        arena_list_push(&fn->parameters, pi);
    }
    Statement *body = new_statement(STATEMENT_BLOCK, 0, 1);
    Expression *slen = new_expression(EXPRESSION_FIELD, 0, 1);
    slen->field.base = mk_name("src");
    slen->field.name = "length";
    arena_list_push(&body->block, mk_decl("n", new_shape(TYPE_LONG, 0, 1), TYPE_LONG, slen));
    Expression *alloc = new_expression(EXPRESSION_NEW, 0, 1);
    Shape *ec = arena_alloc(sizeof *ec);
    *ec = *element;
    alloc->allocation.element = ec;
    alloc->allocation.count = mk_bin(OP_ADD, mk_name("n"), mk_int(added));
    alloc->allocation.checked = true;
    Shape *ds = arena_alloc(sizeof *ds);
    *ds = *ret_sh;
    arena_list_push(&body->block, mk_decl("dst", ds, TYPE_ARRAY, alloc));
    Statement *step = new_statement(STATEMENT_INCREMENT, 0, 1);
    step->increment.target = mk_name("i");
    step->increment.is_increment = true;
    Statement *cp = new_statement(STATEMENT_ASSIGNMENT, 0, 1);
    cp->assignment.target = mk_idx("dst", mk_name("i"));
    cp->assignment.operator = OP_ASSIGN;
    cp->assignment.value = mk_idx("src", mk_name("i"));
    Statement *lbody = new_statement(STATEMENT_BLOCK, 0, 1);
    arena_list_push(&lbody->block, cp);
    Statement *loop = new_statement(STATEMENT_FOR, 0, 1);
    loop->for_statement.initial = mk_decl("i", new_shape(TYPE_LONG, 0, 1), TYPE_LONG, mk_int(0));
    loop->for_statement.condition = mk_bin(OP_LESS, mk_name("i"), mk_name("n"));
    loop->for_statement.step = step;
    loop->for_statement.body = lbody;
    arena_list_push(&body->block, loop);
    for (int i = 0; i < added; i++) {
        char *pn = arena_alloc(16);
        snprintf(pn, 16, "v%d", i);
        Statement *st = new_statement(STATEMENT_ASSIGNMENT, 0, 1);
        st->assignment.target = mk_idx("dst", mk_bin(OP_ADD, mk_name("n"), mk_int(i)));
        st->assignment.operator = OP_ASSIGN;
        st->assignment.value = mk_name(pn);
        arena_list_push(&body->block, st);
    }
    Statement *ret = new_statement(STATEMENT_RETURN, 0, 1);
    ret->return_value = mk_name("dst");
    arena_list_push(&body->block, ret);
    fn->body = body;
    fn->result = RESULT_RESOLVED;
    arena_list_push(&program->functions, fn);
    Checker sub = {.program = program};
    check_function(&sub, fn);
    return fn;
}

ValueType check_slice_literal(Checker *checker, Expression *list) {
    Shape *shape = (Shape *)list->shape;
    resolve_shape(checker->program, shape);
    if (shape->kind != TYPE_ARRAY || shape->count >= 0 || shape->element == NULL) {
        compile_error(list->line, list->column, "invalid slice literal type");
    }
    if (is_aggregate(shape->element->kind)) {
        compile_error(list->line, list->column, "slice literals currently support scalar, pointer, and string elements");
    }
    for (int i = 0; i < list->list.count; i++) {
        Expression *item = LIST_AT(list->list, Expression, i);
        check_store(checker, (Shape *)shape->element, item, "slice element");
        if (shape->element->kind == TYPE_STRING && owned_string(item->shape)) {
            hoist_owned_temporary(checker, item);
        }
    }
    shape->pointer_mode = POINTER_OWNED;
    list->type = TYPE_ARRAY;
    list->shape = shape;
    if (checker->function != NULL) {
        checker->function->has_managed_values = true;
    }
    return TYPE_ARRAY;
}

ValueType check_append(Checker *checker, Expression *call) {
    if (call->call.arguments.count < 2) {
        compile_error(call->line, call->column, "append takes a slice and at least one value, as in append(s, x)");
    }
    Expression *base = LIST_AT(call->call.arguments, Expression, 0);
    if (check_expression(checker, base) != TYPE_ARRAY || base->shape == NULL || base->shape->element == NULL) {
        compile_error(base->line, base->column, "append needs a slice or array as its first argument");
    }
    const Shape *elem = base->shape->element;
    if (is_aggregate(elem->kind)) {
        compile_error(call->line, call->column, "append currently supports scalar, pointer, and string elements");
    }
    for (int i = 1; i < call->call.arguments.count; i++) {
        Expression *item = LIST_AT(call->call.arguments, Expression, i);
        check_store(checker, (Shape *)elem, item, "append value");
        if (elem->kind == TYPE_STRING && owned_string(item->shape)) {
            hoist_owned_temporary(checker, item);
        }
    }
    if (!uses_direct_append(checker->program->cpu)) {
        if (managed_array(base->shape)) {
            hoist_owned_temporary(checker, base);
        }
        Function *helper = ensure_append_helper(checker->program, elem, call->call.arguments.count - 1,
                                                checker->function != NULL ? checker->function->source_text : "");
        call->call.name = helper->name;
        call->call.target = helper;
        call->shape = helper->return_shape;
        call->type = helper->return_type;
        if (checker->function != NULL) {
            checker->function->has_managed_values = true;
        }
        return helper->return_type;
    }
    Shape *shape = new_shape(TYPE_ARRAY, call->line, call->column);
    shape->count = -1;
    shape->element = elem;
    shape->pointer_mode = POINTER_OWNED;
    call->shape = shape;
    call->type = TYPE_ARRAY;
    call->call.is_append = true;
    if (checker->function != NULL) {
        checker->function->has_managed_values = true;
    }
    return TYPE_ARRAY;
}
