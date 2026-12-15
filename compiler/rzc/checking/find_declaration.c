#include "checking/declaration_names.h"

#include <string.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

void *find_declaration(const DeclarationIndex *index, const PointerList *list, size_t offset, const char *name) {
#ifdef RAZUM_NATIVE_FRONTEND
    if (index != NULL) {
        return index->items == NULL ? NULL : rzc_declaration_name(index->items, index->capacity, name, NULL);
    }
#else
    (void)index;
#endif
    for (int position = 0; position < list->count; position++) {
        void *item = list->items[position];
        if (strcmp(declaration_name(item, offset), name) == 0) {
            return item;
        }
    }
    return NULL;
}
