#include "verify/verify_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ms(void) {
    return (double)clock() * 1000.0 / (double)CLOCKS_PER_SEC;
}

static void print_json_escaped(const char *s) {
    putchar('"');
    for (; *s != '\0'; s++) {
        if (*s == '"' || *s == '\\') { putchar('\\'); }
        putchar(*s);
    }
    putchar('"');
}

static const char *status_label(VStatus st) {
    return st == V_PROVED ? "PROVED" : st == V_DISPROVED ? "DISPROVED" : "UNKNOWN";
}

int verify_program(const Program *program, bool json_output) {
    double t0 = now_ms();
    VContext *ctx = calloc(1, sizeof *ctx);
    ctx->program = program;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if (fn->is_library || !fn->body_checked || fn->body == NULL || fn->extern_dll != NULL) {
            continue;
        }
        vverify_function(ctx, fn);
    }
    int proved = 0;
    int disproved = 0;
    int unknown = 0;
    for (int i = 0; i < ctx->count; i++) {
        if (ctx->items[i].status == V_PROVED) { proved++; }
        else if (ctx->items[i].status == V_DISPROVED) { disproved++; }
        else { unknown++; }
    }
    double elapsed = now_ms() - t0;

    if (json_output) {
        printf("{\"file\":");
        print_json_escaped(program->main_path != NULL ? program->main_path : "");
        printf(",\"proved\":%d,\"disproved\":%d,\"unknown\":%d,\"ms\":%.2f,\"obligations\":[",
               proved, disproved, unknown, elapsed);
        for (int i = 0; i < ctx->count; i++) {
            const VObligation *o = &ctx->items[i];
            if (i > 0) { putchar(','); }
            printf("{\"function\":");
            print_json_escaped(o->func_name);
            printf(",\"kind\":");
            print_json_escaped(o->kind);
            printf(",\"line\":%d,\"status\":", o->line);
            print_json_escaped(status_label(o->status));
            printf(",\"property\":");
            print_json_escaped(o->desc);
            if (o->counterexample[0] != '\0') {
                printf(",\"counterexample\":");
                print_json_escaped(o->counterexample);
            }
            putchar('}');
        }
        printf("]}\n");
    } else {
        printf("Verifying %s ...\n", program->main_path != NULL ? program->main_path : "<stdin>");
        for (int i = 0; i < ctx->count; i++) {
            const VObligation *o = &ctx->items[i];
            printf("  [%-9s] %s (line %d): %s (%s)\n", status_label(o->status), o->func_name, o->line, o->kind, o->desc);
            if (o->status == V_DISPROVED && o->counterexample[0] != '\0') {
                printf("              counterexample: %s\n", o->counterexample);
            }
        }
        printf("\nSummary: %d proved, %d disproved, %d unknown (%.2f ms)\n", proved, disproved, unknown, elapsed);
    }
    free(ctx);
    return disproved == 0 ? 0 : 1;
}
