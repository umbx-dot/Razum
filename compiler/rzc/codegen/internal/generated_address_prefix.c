#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
typedef struct {
    const char *name;
    size_t length;
    int flag;
    int exclusive;
} AddressQualifier;

static AddressQualifier address_qualifier(char initial) {
    switch (assembly_ascii_lower(initial)) {
        case 'r': return (AddressQualifier){"rel", 3, ADDRESS_RELATIVE, ADDRESS_RELATIVE | ADDRESS_ABSOLUTE};
        case 'a': return (AddressQualifier){"abs", 3, ADDRESS_ABSOLUTE, ADDRESS_RELATIVE | ADDRESS_ABSOLUTE};
        case 'n': return (AddressQualifier){"nosplit", 7, ADDRESS_NO_SPLIT, ADDRESS_NO_SPLIT};
        case 'b': return (AddressQualifier){"byte", 4, ADDRESS_DISPLACEMENT_BYTE,
                                          ADDRESS_DISPLACEMENT_BYTE | ADDRESS_DISPLACEMENT_DWORD};
        case 'd': return (AddressQualifier){"dword", 5, ADDRESS_DISPLACEMENT_DWORD,
                                          ADDRESS_DISPLACEMENT_BYTE | ADDRESS_DISPLACEMENT_DWORD};
        default: return (AddressQualifier){0};
    }
}

int generated_address_prefix(char **text) {
    int flags = 0;
    for (;;) {
        AddressQualifier qualifier = address_qualifier(**text);
        size_t length = qualifier.length;
        if (length == 0 || !assembly_word_matches(*text, qualifier.name, length) ||
            ((*text)[length] != ' ' && (*text)[length] != '\t')) {
            return flags;
        }
        if ((flags & qualifier.exclusive) != 0) {
            return -1;
        }
        flags |= qualifier.flag;
        *text = generated_trim(*text + length + 1);
    }
}
#endif
