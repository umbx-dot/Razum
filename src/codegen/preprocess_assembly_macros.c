#include "codegen/assembly_macros.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/codegen.h"
#include "common/arena.h"

static bool horizontal_space(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

static bool context_name(const char *line, const char *end) {
    return end - line > 1 && line[0] == '%' && line[1] == '$';
}

typedef enum {
    MACRO_UNKNOWN, MACRO_DEFINE, MACRO_XDEFINE, MACRO_UNDEF, MACRO_ASSIGN, MACRO_IDEFINE, MACRO_IXDEFINE, MACRO_IASSIGN,
    MACRO_STRLEN, MACRO_STRCAT, MACRO_SUBSTR, MACRO_ISTRLEN, MACRO_ISTRCAT, MACRO_ISUBSTR, MACRO_DEFSTR, MACRO_IDEFSTR,
    MACRO_DEFTOK, MACRO_IDEFTOK, MACRO_DEFALIAS, MACRO_IDEFALIAS, MACRO_UNDEFALIAS, MACRO_ALIASES, MACRO_CLEAR,
    MACRO_IFDEF, MACRO_IFNDEF, MACRO_ELIFDEF, MACRO_ELIFNDEF, MACRO_ELSE, MACRO_ENDIF, MACRO_IF, MACRO_ELIF,
    MACRO_IFMACRO, MACRO_IFNMACRO, MACRO_ELIFMACRO, MACRO_ELIFNMACRO,
    MACRO_IFIDN, MACRO_IFNIDN, MACRO_ELIFIDN, MACRO_ELIFNIDN,
    MACRO_IFIDNI, MACRO_IFNIDNI, MACRO_ELIFIDNI, MACRO_ELIFNIDNI,
    MACRO_IFID, MACRO_IFNID, MACRO_ELIFID, MACRO_ELIFNID,
    MACRO_IFNUM, MACRO_IFNNUM, MACRO_ELIFNUM, MACRO_ELIFNNUM,
    MACRO_IFSTR, MACRO_IFNSTR, MACRO_ELIFSTR, MACRO_ELIFNSTR,
    MACRO_IFTOKEN, MACRO_IFNTOKEN, MACRO_ELIFTOKEN, MACRO_ELIFNTOKEN,
    MACRO_IFEMPTY, MACRO_IFNEMPTY, MACRO_ELIFEMPTY, MACRO_ELIFNEMPTY,
    MACRO_PUSH, MACRO_POP, MACRO_REPL, MACRO_IFCTX, MACRO_IFNCTX, MACRO_ELIFCTX, MACRO_ELIFNCTX,
    MACRO_IFDEFALIAS, MACRO_IFNDEFALIAS, MACRO_ELIFDEFALIAS, MACRO_ELIFNDEFALIAS
} MacroCommand;

static MacroCommand macro_command(const char *line, const char *end, const char **arguments) {
    static const char *const names[] = {"", "%define", "%xdefine", "%undef", "%assign", "%idefine", "%ixdefine", "%iassign",
                                        "%strlen", "%strcat", "%substr", "%istrlen", "%istrcat", "%isubstr", "%defstr", "%idefstr",
                                        "%deftok", "%ideftok", "%defalias", "%idefalias", "%undefalias", "%aliases", "%clear",
                                        "%ifdef", "%ifndef", "%elifdef", "%elifndef", "%else", "%endif", "%if", "%elif",
                                        "%ifmacro", "%ifnmacro", "%elifmacro", "%elifnmacro",
                                        "%ifidn", "%ifnidn", "%elifidn", "%elifnidn",
                                        "%ifidni", "%ifnidni", "%elifidni", "%elifnidni",
                                        "%ifid", "%ifnid", "%elifid", "%elifnid",
                                        "%ifnum", "%ifnnum", "%elifnum", "%elifnnum",
                                        "%ifstr", "%ifnstr", "%elifstr", "%elifnstr",
                                        "%iftoken", "%ifntoken", "%eliftoken", "%elifntoken",
                                        "%ifempty", "%ifnempty", "%elifempty", "%elifnempty",
                                        "%push", "%pop", "%repl", "%ifctx", "%ifnctx", "%elifctx", "%elifnctx",
                                        "%ifdefalias", "%ifndefalias", "%elifdefalias", "%elifndefalias"};
    const char *word = line;
    while (line < end && !horizontal_space(*line) && *line != ';') {
        line++;
    }
    size_t width = (size_t)(line - word);
    for (size_t index = 1; index < sizeof names / sizeof *names; index++) {
        if (strlen(names[index]) == width && assembly_word_matches(word, names[index], width)) {
            while (line < end && horizontal_space(*line)) {
                line++;
            }
            *arguments = line;
            return (MacroCommand)index;
        }
    }
    return MACRO_UNKNOWN;
}

static AssemblyDefinition definition_command(MacroCommand command) {
    static const AssemblyDefinition definitions[] = {
        [MACRO_DEFINE] = {ASSEMBLY_DEFINE, false}, [MACRO_XDEFINE] = {ASSEMBLY_XDEFINE, false},
        [MACRO_UNDEF] = {ASSEMBLY_UNDEF, false}, [MACRO_ASSIGN] = {ASSEMBLY_ASSIGN, false},
        [MACRO_IDEFINE] = {ASSEMBLY_DEFINE, true}, [MACRO_IXDEFINE] = {ASSEMBLY_XDEFINE, true},
        [MACRO_IASSIGN] = {ASSEMBLY_ASSIGN, true},
        [MACRO_STRLEN] = {ASSEMBLY_STRLEN, false}, [MACRO_ISTRLEN] = {ASSEMBLY_STRLEN, true},
        [MACRO_STRCAT] = {ASSEMBLY_STRCAT, false}, [MACRO_ISTRCAT] = {ASSEMBLY_STRCAT, true},
        [MACRO_SUBSTR] = {ASSEMBLY_SUBSTR, false}, [MACRO_ISUBSTR] = {ASSEMBLY_SUBSTR, true},
        [MACRO_DEFSTR] = {ASSEMBLY_DEFSTR, false}, [MACRO_IDEFSTR] = {ASSEMBLY_DEFSTR, true},
        [MACRO_DEFTOK] = {ASSEMBLY_DEFTOK, false}, [MACRO_IDEFTOK] = {ASSEMBLY_DEFTOK, true},
        [MACRO_DEFALIAS] = {ASSEMBLY_DEFALIAS, false}, [MACRO_IDEFALIAS] = {ASSEMBLY_DEFALIAS, true},
        [MACRO_UNDEFALIAS] = {ASSEMBLY_UNDEFALIAS, false},
    };
    return command <= MACRO_UNDEFALIAS ? definitions[command] : (AssemblyDefinition){0};
}

bool assembly_macro_directive(const char *line, size_t length) {
    const char *arguments;
    return macro_command(line, line + length, &arguments) != MACRO_UNKNOWN ||
           assembly_multiline_directive(line, length) != ASSEMBLY_MULTILINE_NONE ||
           assembly_repeat_command(line, length, &arguments) != ASSEMBLY_REPEAT_NONE;
}

const char *assembly_body_directive_arguments(const char *line, size_t length) {
    const char *end = line + length;
    while (line < end && horizontal_space(*line)) {
        line++;
    }
    if (line == end || *line != '%') {
        return NULL;
    }
    const char *arguments;
    MacroCommand command = macro_command(line, end, &arguments);
    if (command == MACRO_UNKNOWN) {
        return NULL;
    }
    if (definition_command(command).kind != ASSEMBLY_NOT_DEFINITION && !context_name(arguments, end)) {
        return NULL;
    }
    return arguments;
}

typedef enum {
    CONDITION_DEFINED, CONDITION_ALIAS, CONDITION_INTEGER, CONDITION_MULTILINE, CONDITION_CONTEXT, CONDITION_TOKENS, CONDITION_TOKENS_INSENSITIVE,
    CONDITION_IDENTIFIER, CONDITION_NUMBER, CONDITION_STRING, CONDITION_SINGLE, CONDITION_EMPTY
} MacroCondition;

typedef struct {
    MacroCondition kind;
    bool alternate;
    bool inverted;
} ConditionRule;

static bool localize_arguments(const AssemblyMacros *macros, const char **name, const char **end) {
    if (memchr(*name, '%', (size_t)(*end - *name)) == NULL) {
        return true;
    }
    TextBuffer localized = {0};
    bool valid = localize_assembly_context_symbols(macros, &localized, *name, *end, ASSEMBLY_EXPAND_USE);
    if (valid && localized.data != NULL) {
        *name = arena_copy_text(localized.data, localized.length);
        *end = *name + localized.length;
    }
    free(localized.data);
    return valid;
}

static bool condition_directive(AssemblyMacros *macros, MacroCommand command, const char *name, const char *end,
                               size_t base_depth) {
    if (command == MACRO_ELSE || command == MACRO_ENDIF) {
        AssemblyBranch branch = command == MACRO_ELSE ? ASSEMBLY_BRANCH_ELSE : ASSEMBLY_BRANCH_END;
        return name == end && apply_assembly_branch(macros, branch, false, base_depth);
    }
    static const ConditionRule rules[] = {
        [MACRO_IFDEF] = {CONDITION_DEFINED, false, false}, [MACRO_IFNDEF] = {CONDITION_DEFINED, false, true},
        [MACRO_ELIFDEF] = {CONDITION_DEFINED, true, false}, [MACRO_ELIFNDEF] = {CONDITION_DEFINED, true, true},
        [MACRO_IFDEFALIAS] = {CONDITION_ALIAS, false, false}, [MACRO_IFNDEFALIAS] = {CONDITION_ALIAS, false, true},
        [MACRO_ELIFDEFALIAS] = {CONDITION_ALIAS, true, false}, [MACRO_ELIFNDEFALIAS] = {CONDITION_ALIAS, true, true},
        [MACRO_IF] = {CONDITION_INTEGER, false, false}, [MACRO_ELIF] = {CONDITION_INTEGER, true, false},
        [MACRO_IFMACRO] = {CONDITION_MULTILINE, false, false}, [MACRO_IFNMACRO] = {CONDITION_MULTILINE, false, true},
        [MACRO_ELIFMACRO] = {CONDITION_MULTILINE, true, false}, [MACRO_ELIFNMACRO] = {CONDITION_MULTILINE, true, true},
        [MACRO_IFIDN] = {CONDITION_TOKENS, false, false}, [MACRO_IFNIDN] = {CONDITION_TOKENS, false, true},
        [MACRO_ELIFIDN] = {CONDITION_TOKENS, true, false}, [MACRO_ELIFNIDN] = {CONDITION_TOKENS, true, true},
        [MACRO_IFIDNI] = {CONDITION_TOKENS_INSENSITIVE, false, false}, [MACRO_IFNIDNI] = {CONDITION_TOKENS_INSENSITIVE, false, true},
        [MACRO_ELIFIDNI] = {CONDITION_TOKENS_INSENSITIVE, true, false}, [MACRO_ELIFNIDNI] = {CONDITION_TOKENS_INSENSITIVE, true, true},
        [MACRO_IFID] = {CONDITION_IDENTIFIER, false, false}, [MACRO_IFNID] = {CONDITION_IDENTIFIER, false, true},
        [MACRO_ELIFID] = {CONDITION_IDENTIFIER, true, false}, [MACRO_ELIFNID] = {CONDITION_IDENTIFIER, true, true},
        [MACRO_IFNUM] = {CONDITION_NUMBER, false, false}, [MACRO_IFNNUM] = {CONDITION_NUMBER, false, true},
        [MACRO_ELIFNUM] = {CONDITION_NUMBER, true, false}, [MACRO_ELIFNNUM] = {CONDITION_NUMBER, true, true},
        [MACRO_IFSTR] = {CONDITION_STRING, false, false}, [MACRO_IFNSTR] = {CONDITION_STRING, false, true},
        [MACRO_ELIFSTR] = {CONDITION_STRING, true, false}, [MACRO_ELIFNSTR] = {CONDITION_STRING, true, true},
        [MACRO_IFTOKEN] = {CONDITION_SINGLE, false, false}, [MACRO_IFNTOKEN] = {CONDITION_SINGLE, false, true},
        [MACRO_ELIFTOKEN] = {CONDITION_SINGLE, true, false}, [MACRO_ELIFNTOKEN] = {CONDITION_SINGLE, true, true},
        [MACRO_IFEMPTY] = {CONDITION_EMPTY, false, false}, [MACRO_IFNEMPTY] = {CONDITION_EMPTY, false, true},
        [MACRO_ELIFEMPTY] = {CONDITION_EMPTY, true, false}, [MACRO_ELIFNEMPTY] = {CONDITION_EMPTY, true, true},
        [MACRO_IFCTX] = {CONDITION_CONTEXT, false, false}, [MACRO_IFNCTX] = {CONDITION_CONTEXT, false, true},
        [MACRO_ELIFCTX] = {CONDITION_CONTEXT, true, false}, [MACRO_ELIFNCTX] = {CONDITION_CONTEXT, true, true},
    };
    ConditionRule rule = rules[command];
    bool evaluate = macros->active;
    if (rule.alternate) {
        if (macros->depth == base_depth) {
            return false;
        }
        const AssemblyConditional *branch = &macros->conditions[macros->depth - 1];
        evaluate = branch->parent_active && !branch->taken && !branch->has_else;
    }
    bool tests_name = rule.kind == CONDITION_DEFINED || rule.kind == CONDITION_ALIAS;
    if (evaluate && tests_name && !localize_arguments(macros, &name, &end)) {
        return false;
    }
    bool matches = false;
    if (tests_name) {
        if (evaluate && !evaluate_assembly_macro_names(macros, name, end, rule.kind == CONDITION_ALIAS, &matches)) {
            return false;
        }
    } else if (evaluate && rule.kind == CONDITION_INTEGER) {
        uint64_t value;
        if (!evaluate_macro_expression(macros, name, end, &value)) {
            return false;
        }
        matches = value != 0;
    } else if (evaluate && rule.kind == CONDITION_MULTILINE) {
        if (!evaluate_assembly_macro_range(macros, name, end, &matches)) {
            return false;
        }
    } else if (evaluate && rule.kind == CONDITION_CONTEXT) {
        if (!evaluate_assembly_context(macros, name, end, &matches)) {
            return false;
        }
    } else if (evaluate && rule.kind >= CONDITION_IDENTIFIER) {
        static const AssemblyTokenTest tests[] = {
            [CONDITION_IDENTIFIER] = ASSEMBLY_TEST_IDENTIFIER, [CONDITION_NUMBER] = ASSEMBLY_TEST_NUMBER,
            [CONDITION_STRING] = ASSEMBLY_TEST_STRING, [CONDITION_SINGLE] = ASSEMBLY_TEST_SINGLE,
            [CONDITION_EMPTY] = ASSEMBLY_TEST_EMPTY,
        };
        if (!evaluate_assembly_token_type(macros, name, end, tests[rule.kind], &matches)) {
            return false;
        }
    } else if (evaluate &&
               !evaluate_assembly_token_match(macros, name, end, rule.kind == CONDITION_TOKENS_INSENSITIVE, &matches)) {
        return false;
    }
    AssemblyBranch branch = rule.alternate ? ASSEMBLY_BRANCH_NEXT : ASSEMBLY_BRANCH_BEGIN;
    return apply_assembly_branch(macros, branch, evaluate && (matches != rule.inverted), base_depth);
}

bool preprocess_assembly_line(AssemblyMacros *macros, TextBuffer *output, const char *line, size_t length, size_t base_depth) {
    const char *end = line + length;
    const char *start = line;
    while (start < end && horizontal_space(*start)) {
        start++;
    }
    if (start < end && *start == '%' && !context_name(start, end)) {
        end = start + assembly_visible_length(start, (size_t)(end - start));
        while (end > start && horizontal_space(end[-1])) {
            end--;
        }
        const char *name;
        MacroCommand command = macro_command(start, end, &name);
        if (command == MACRO_UNKNOWN) {
            return false;
        }
        AssemblyDefinition definition = definition_command(command);
        if (definition.kind != ASSEMBLY_NOT_DEFINITION) {
            if (!macros->active) {
                return true;
            }
            if (definition.kind >= ASSEMBLY_STRLEN) {
                return define_assembly_string_macro(macros, definition, name, end);
            }
            if (context_name(name, end)) {
                return define_assembly_context_macro(macros, definition, name, end);
            }
            return define_assembly_macro(macros, definition, name, end, 0);
        }
        if (command == MACRO_CLEAR) {
            if (end - name != 8 || !assembly_word_matches(name, "defalias", 8)) {
                return false;
            }
            if (macros->active) {
                macros->aliases.count = 0;
            }
            return true;
        }
        if (command == MACRO_ALIASES) {
            bool enabled = end - name == 2 && assembly_word_matches(name, "on", 2);
            if (!enabled && (end - name != 3 || !assembly_word_matches(name, "off", 3))) {
                return false;
            }
            if (macros->active) {
                macros->aliases_disabled = !enabled;
            }
            return true;
        }
        if (command == MACRO_PUSH || command == MACRO_POP || command == MACRO_REPL) {
            AssemblyContextChange change = command == MACRO_PUSH ? ASSEMBLY_CONTEXT_PUSH :
                                           command == MACRO_POP ? ASSEMBLY_CONTEXT_POP : ASSEMBLY_CONTEXT_RENAME;
            return !macros->active || apply_assembly_context(macros, change, name, end);
        }
        return condition_directive(macros, command, name, end, base_depth);
    }
    if (!macros->active) {
        return true;
    }
    if (macros->defines.count != 0 || (!macros->aliases_disabled && macros->aliases.count != 0) || memchr(line, '%', length) != NULL) {
        return expand_assembly_multiline(output, macros, line, length);
    }
    text_append_bytes(output, line, length);
    text_append_bytes(output, "\n", 1);
    return true;
}
