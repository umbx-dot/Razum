#pragma once

#include "common/list.h"
#include "common/text_buffer.h"

#include <stdbool.h>
#include <stdint.h>

enum { ASSEMBLY_CONDITIONAL_LIMIT = 64 };
enum { ASSEMBLY_MACRO_PARAMETERS = 16, ASSEMBLY_MACRO_BYTES = 65536, ASSEMBLY_FORMAL_FIRST = 16 };
#define ASSEMBLY_MACRO_LOCAL_PREFIX "..@rz_macro_"

typedef struct {
    const char *text;
    size_t length;
} AssemblyTokenSpan;

typedef enum {
    ASSEMBLY_BRANCH_BEGIN,
    ASSEMBLY_BRANCH_NEXT,
    ASSEMBLY_BRANCH_ELSE,
    ASSEMBLY_BRANCH_END
} AssemblyBranch;

typedef struct {
    int minimum;
    int maximum;
    bool greedy;
} AssemblyArity;

typedef struct {
    const char *name;
    size_t name_length;
    const char *value;
    size_t value_length;
    AssemblyTokenSpan *parameters;
    int arity;
    AssemblyArity multiline_arity;
    int default_count;
    size_t context_key;
    bool multiline;
    bool captured;
    bool insensitive;
} AssemblyDefine;

typedef struct {
    bool parent_active;
    bool taken;
    bool has_else;
} AssemblyConditional;

typedef struct {
    PointerList defines;
    PointerList aliases;
    PointerList contexts;
    PointerList *inputs;
    size_t available_bytes;
    size_t source_depth;
    AssemblyConditional conditions[ASSEMBLY_CONDITIONAL_LIMIT];
    size_t depth;
    size_t macro_expansions;
    bool aliases_disabled;
    bool active;
} AssemblyMacros;

typedef enum {
    ASSEMBLY_NOT_DEFINITION,
    ASSEMBLY_DEFINE,
    ASSEMBLY_XDEFINE,
    ASSEMBLY_UNDEF,
    ASSEMBLY_ASSIGN,
    ASSEMBLY_DEFALIAS,
    ASSEMBLY_UNDEFALIAS,
    ASSEMBLY_STRLEN,
    ASSEMBLY_STRCAT,
    ASSEMBLY_SUBSTR,
    ASSEMBLY_DEFSTR,
    ASSEMBLY_DEFTOK
} AssemblyDefinitionKind;

typedef struct {
    AssemblyDefinitionKind kind;
    bool insensitive;
} AssemblyDefinition;

typedef enum {
    ASSEMBLY_CONTEXT_PUSH, ASSEMBLY_CONTEXT_POP, ASSEMBLY_CONTEXT_RENAME
} AssemblyContextChange;

typedef enum { ASSEMBLY_EXPAND_USE, ASSEMBLY_EXPAND_CAPTURE, ASSEMBLY_EXPAND_STRINGIFY } AssemblyTokenExpansion;

bool apply_assembly_context(AssemblyMacros *macros, AssemblyContextChange change, const char *name, const char *end);
bool evaluate_assembly_context(const AssemblyMacros *macros, const char *line, const char *end, bool *matches);
bool localize_assembly_context_symbols(const AssemblyMacros *macros, TextBuffer *output, const char *line, const char *end,
                                       AssemblyTokenExpansion mode);
bool define_assembly_context_macro(AssemblyMacros *macros, AssemblyDefinition command, const char *name, const char *end);
size_t assembly_qualified_context_key(AssemblyTokenSpan name);
bool define_assembly_string_macro(AssemblyMacros *macros, AssemblyDefinition command, const char *name, const char *end);
void append_assembly_macro_literal(TextBuffer *output, const char *bytes, size_t length);

const char *assembly_macro_name_end(const char *line, const char *end);
bool assembly_define_name_matches(const AssemblyDefine *entry, const char *name, size_t length);
void remove_assembly_define(PointerList *defines, int index);
bool define_assembly_macro(AssemblyMacros *macros, AssemblyDefinition command, const char *name, const char *end, size_t context_key);
bool define_assembly_alias(AssemblyMacros *macros, AssemblyDefinition command, AssemblyTokenSpan name,
                           const char *line, const char *end, size_t context_key);
bool resolve_assembly_alias(const AssemblyMacros *macros, AssemblyTokenSpan *name);
void remove_assembly_aliases(AssemblyMacros *macros, AssemblyTokenSpan name);
int assembly_define_index(const PointerList *defines, const char *name, size_t length);
int assembly_define_arity(const PointerList *defines, const char *name, size_t length, int arity);
bool paste_assembly_tokens(TextBuffer *text, size_t start, const AssemblyTokenSpan *formals, int arity, bool *pasted);
bool expand_assembly_tokens(TextBuffer *expanded, const AssemblyMacros *macros, const char *line, const char *end,
                            AssemblyTokenExpansion mode);
bool expand_assembly_capture(TextBuffer *expanded, const AssemblyMacros *macros, const AssemblyDefine *definition);
const char *capture_assembly_replacement(const AssemblyMacros *macros, const AssemblyDefine *definition, size_t *length);
bool evaluate_macro_expression(const AssemblyMacros *macros, const char *line, const char *end, uint64_t *value);
bool assembly_macros_overlap(const PointerList *defines, const char *text);
typedef enum {
    ASSEMBLY_MULTILINE_NONE,
    ASSEMBLY_MULTILINE_BEGIN,
    ASSEMBLY_MULTILINE_BEGIN_INSENSITIVE,
    ASSEMBLY_MULTILINE_END,
    ASSEMBLY_MULTILINE_REMOVE,
    ASSEMBLY_MULTILINE_REMOVE_INSENSITIVE
} AssemblyMultilineDirective;

typedef enum {
    ASSEMBLY_REPEAT_NONE,
    ASSEMBLY_REPEAT_BEGIN,
    ASSEMBLY_REPEAT_END,
    ASSEMBLY_REPEAT_EXIT,
    ASSEMBLY_REPEAT_ROTATE
} AssemblyRepeatDirective;

enum { ASSEMBLY_REPEAT_LIMIT = 65536 };

AssemblyRepeatDirective assembly_repeat_command(const char *line, size_t length, const char **arguments);
const char *read_assembly_repeat(const char *start, const char *end, AssemblyTokenSpan *body);
AssemblyMultilineDirective assembly_multiline_directive(const char *line, size_t length);
const char *read_assembly_multiline(AssemblyMacros *macros, const char *line, size_t length,
                                    AssemblyMultilineDirective directive);
const char *assembly_braced_arguments(const char *line, const char *end, int *first, int *last);
int assembly_split_arguments(const char *line, const char *end, AssemblyTokenSpan *arguments);
const char *assembly_read_macro_arity(const char *line, const char *end, AssemblyArity *arity);
int assembly_multiline_index(const PointerList *defines, const char *name, size_t length, int arity);
bool substitute_assembly_macro(TextBuffer *line, const char *start, size_t width, const AssemblyTokenSpan *arguments,
                               int arity, size_t expansion);
bool expand_assembly_multiline(TextBuffer *output, AssemblyMacros *macros, const char *line, size_t length);
bool evaluate_assembly_macro_names(const AssemblyMacros *macros, const char *line, const char *end, bool aliases, bool *matches);
bool evaluate_assembly_macro_range(const AssemblyMacros *macros, const char *line, const char *end, bool *matches);
bool evaluate_assembly_token_match(const AssemblyMacros *macros, const char *line, const char *end, bool insensitive, bool *matches);
typedef enum {
    ASSEMBLY_TEST_IDENTIFIER, ASSEMBLY_TEST_NUMBER, ASSEMBLY_TEST_STRING, ASSEMBLY_TEST_SINGLE, ASSEMBLY_TEST_EMPTY
} AssemblyTokenTest;
bool evaluate_assembly_token_type(const AssemblyMacros *macros, const char *line, const char *end,
                                  AssemblyTokenTest test, bool *matches);
const char *assembly_body_directive_arguments(const char *line, size_t length);
bool assembly_macro_directive(const char *line, size_t length);
bool expand_assembly_binary_line(AssemblyMacros *macros, TextBuffer *output, const char *line, size_t length, bool *matched);
bool expand_assembly_include(AssemblyMacros *macros, TextBuffer *output, const char *arguments, const char *end);
bool apply_assembly_branch(AssemblyMacros *macros, AssemblyBranch branch, bool matches, size_t base_depth);
bool preprocess_assembly_line(AssemblyMacros *macros, TextBuffer *output, const char *line, size_t length, size_t base_depth);
