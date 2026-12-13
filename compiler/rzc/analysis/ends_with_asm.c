#include "analysis/analysis.h"

bool ends_with_asm(const Statement *body) {
    if (body->block.count == 0) {
        return false;
    }
    const Statement *last = LIST_AT(body->block, Statement, body->block.count - 1);
    return last->kind == STATEMENT_ASM || (last->kind == STATEMENT_BLOCK && last->is_unsafe && ends_with_asm(last));
}
