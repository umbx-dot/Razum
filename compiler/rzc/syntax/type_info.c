#include "syntax/syntax.h"

#include <string.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static const TypeInfo TYPES[TYPE_COUNT] = {
    [TYPE_UNKNOWN] = {"unknown", "an unknown value", 0, KIND_NONE, false},
    [TYPE_VOID] = {"void", "void", 0, KIND_NONE, false},
    [TYPE_BOOL] = {"bool", "a bool", 1, KIND_BOOL, false},
    [TYPE_CHAR] = {"char", "a char", 1, KIND_INTEGER, false},
    [TYPE_BYTE] = {"byte", "a byte", 1, KIND_INTEGER, false},
    [TYPE_SBYTE] = {"i8", "an i8", 1, KIND_INTEGER, true},
    [TYPE_SHORT] = {"i16", "an i16", 2, KIND_INTEGER, true},
    [TYPE_USHORT] = {"u16", "a u16", 2, KIND_INTEGER, false},
    [TYPE_INT] = {"i32", "an i32", 4, KIND_INTEGER, true},
    [TYPE_UINT] = {"u32", "a u32", 4, KIND_INTEGER, false},
    [TYPE_LONG] = {"int", "an int", 8, KIND_INTEGER, true},
    [TYPE_ULONG] = {"u64", "a u64", 8, KIND_INTEGER, false},
    [TYPE_FLOAT] = {"f32", "an f32", 4, KIND_FLOATING, true},
    [TYPE_DOUBLE] = {"float", "a float", 8, KIND_FLOATING, true},
    [TYPE_STRING] = {"string", "a string", 8, KIND_STRING, false},
    [TYPE_POINTER] = {"pointer", "a pointer", 8, KIND_POINTER, false},
    [TYPE_FUNCTION] = {"function", "a function", 8, KIND_POINTER, false},
    [TYPE_ARRAY] = {"array", "an array", 0, KIND_AGGREGATE, false},
    [TYPE_STRUCT] = {"struct", "a struct", 0, KIND_AGGREGATE, false},
};

const TypeInfo *type_info(ValueType type) {
    return &TYPES[type];
}

ValueType type_from_name(const char *name) {
#ifdef RAZUM_NATIVE_FRONTEND
    return (ValueType)rzc_type_from_name(name);
#else
    if (strcmp(name, "u8") == 0) {
        return TYPE_BYTE;
    }
    if (strcmp(name, "i64") == 0) {
        return TYPE_LONG;
    }
    if (strcmp(name, "f64") == 0) {
        return TYPE_DOUBLE;
    }
    if (strcmp(name, "error") == 0) {
        return TYPE_STRING;
    }
    for (int type = TYPE_VOID; type <= TYPE_STRING; type++) {
        if (strcmp(TYPES[type].name, name) == 0) {
            return (ValueType)type;
        }
    }
    return TYPE_UNKNOWN;
#endif
}

const char *type_name(ValueType type) {
    return TYPES[type].name;
}

const char *type_with_article(ValueType type) {
    return TYPES[type].with_article;
}
