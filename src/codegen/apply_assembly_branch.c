#include "codegen/assembly_macros.h"

bool apply_assembly_branch(AssemblyMacros *macros, AssemblyBranch branch, bool matches, size_t base_depth) {
    if (branch == ASSEMBLY_BRANCH_BEGIN) {
        if (macros->depth == ASSEMBLY_CONDITIONAL_LIMIT) {
            return false;
        }
        macros->conditions[macros->depth++] = (AssemblyConditional){.parent_active = macros->active, .taken = matches};
        macros->active = macros->active && matches;
        return true;
    }
    if (macros->depth == base_depth) {
        return false;
    }
    AssemblyConditional *condition = &macros->conditions[macros->depth - 1];
    if (branch == ASSEMBLY_BRANCH_END) {
        macros->active = condition->parent_active;
        macros->depth--;
        return true;
    }
    if (condition->has_else) {
        return false;
    }
    condition->has_else = branch == ASSEMBLY_BRANCH_ELSE;
    macros->active = condition->parent_active && !condition->taken && (matches || condition->has_else);
    condition->taken |= matches;
    return true;
}
