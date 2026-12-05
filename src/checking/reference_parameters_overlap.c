#include "checking/reference_lifetime.h"

bool reference_parameters_overlap(const ReferenceParameter *first, const ReferenceParameter *second) {
    for (const ReferenceParameter *left = first; left != NULL; left = left->next) {
        for (const ReferenceParameter *right = second; right != NULL; right = right->next) {
            if (left->index == right->index && left->kind == right->kind && left->offset == right->offset) {
                return true;
            }
        }
    }
    return false;
}
