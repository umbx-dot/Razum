#include "format/format_internal.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

#ifndef RAZUM_NATIVE_FRONTEND
static bool is_pointer_type_star(const FmtToken *tokens, int count, int i) {
    if (i == 0) {
        return true;
    }
    FmtToken prev = tokens[i - 1];
    if (prev.kind == FT_OP && (format_tok_eq(prev, "(") || format_tok_eq(prev, "[") || format_tok_eq(prev, ",") ||
                               format_tok_eq(prev, "]") || format_tok_eq(prev, "*") || format_tok_eq(prev, "?*") ||
                               format_tok_eq(prev, "=") || format_tok_eq(prev, ":=") || format_tok_eq(prev, "?") ||
                               format_tok_eq(prev, ":"))) {
        return true;
    }
    if (prev.kind == FT_WORD) {
        if (i + 1 < count && tokens[i + 1].kind == FT_WORD) {
            if (i >= 2 && format_tok_eq(tokens[i - 2], "var")) return true;
            if (i >= 2 && format_tok_eq(tokens[i - 2], "const")) return true;
            if (i == 1 && count >= 3 && tokens[0].kind == FT_WORD && tokens[1].kind == FT_OP) {
                bool has_eq = false;
                for (int k = i + 1; k < count; k++) {
                    if (format_tok_eq(tokens[k], "=") || format_tok_eq(tokens[k], ":=")) {
                        has_eq = true;
                        break;
                    }
                }
                if (!has_eq) {
                    return true;
                }
            }
        }
        if (format_prev_allows_unary(true, prev)) {
            return true;
        }
        if (i >= 2 && format_tok_eq(tokens[i - 2], "(") && i + 1 < count && tokens[i + 1].kind == FT_WORD) {
            return true;
        }
        if (i >= 2 && format_tok_eq(tokens[i - 2], ",") && i + 1 < count && tokens[i + 1].kind == FT_WORD) {
            return true;
        }
    }
    if (prev.kind == FT_OP && format_tok_eq(prev, ")")) {
        if (i + 1 < count && tokens[i + 1].kind == FT_WORD) {
            for (int k = 0; k < i; k++) {
                if (format_tok_eq(tokens[k], "func")) {
                    return true;
                }
            }
        }
    }
    return false;
}
#endif

bool format_needs_space_between(const FmtToken *tokens, int count, int i, bool in_case_line, bool in_import_block) {
#ifdef RAZUM_NATIVE_FRONTEND
    return rzc_fmt_needs_space((NativeFmtToken *)(uintptr_t)tokens, (int32_t)count, (int32_t)i,
                               in_case_line ? 1 : 0, in_import_block ? 1 : 0) != 0;
#else
    FmtToken prev = tokens[i - 1];
    FmtToken curr = tokens[i];
    if (curr.kind == FT_COMMENT || prev.kind == FT_COMMENT) {
        return true;
    }
    if (in_import_block) {
        return false;
    }
    if (format_tok_eq(curr, ",") || format_tok_eq(curr, ";") || format_tok_eq(curr, ")") || format_tok_eq(curr, "]") || format_tok_eq(curr, ".")) {
        return false;
    }
    if (format_tok_eq(prev, "(") || format_tok_eq(prev, "[") || format_tok_eq(prev, ".")) {
        return false;
    }
    if (format_tok_eq(curr, "++") || format_tok_eq(curr, "--")) {
        return false;
    }
    if (format_tok_eq(prev, "!") || format_tok_eq(prev, "~") || format_tok_eq(prev, "?*")) {
        return false;
    }
    if (format_tok_eq(curr, ":")) {
        if (in_case_line) {
            return false;
        }
        int q = 0;
        for (int k = 0; k < i; k++) {
            if (format_tok_eq(tokens[k], "?")) q++;
            else if (format_tok_eq(tokens[k], ":")) q--;
        }
        return q > 0;
    }
    if (format_tok_eq(prev, ":")) {
        return true;
    }
    if (format_tok_eq(curr, "(")) {
        if (format_tok_eq(prev, "func")) {
            return i + 1 < count && tokens[i + 1].kind == FT_WORD && i + 2 < count &&
                   !format_tok_eq(tokens[i + 2], ")") && !format_tok_eq(tokens[i + 2], ",");
        }
        return format_is_keyword_with_space(prev) || format_is_assign_or_spaced_op(prev) ||
               format_tok_eq(prev, "-") || format_tok_eq(prev, "*") || format_tok_eq(prev, "&") || format_tok_eq(prev, ",") || format_tok_eq(prev, ";");
    }
    if (format_tok_eq(curr, "[")) {
        return format_is_keyword_with_space(prev) || format_is_assign_or_spaced_op(prev) ||
               format_tok_eq(prev, "-") || format_tok_eq(prev, "*") || format_tok_eq(prev, "&") || format_tok_eq(prev, ",") ||
               format_tok_eq(prev, ";") || format_tok_eq(prev, ")") ||
               (prev.kind == FT_WORD && i >= 2 &&
                (format_tok_eq(tokens[i - 2], "var") || format_tok_eq(tokens[i - 2], "const") ||
                 format_tok_eq(tokens[i - 2], "(") || format_tok_eq(tokens[i - 2], ",")));
    }
    if (format_tok_eq(curr, "{")) {
        if (format_tok_eq(prev, "{")) {
            return false;
        }
        if (prev.kind == FT_WORD && !format_is_keyword_with_space(prev) && !format_tok_eq(prev, "func") &&
            !format_tok_eq(prev, "asm") && !format_tok_eq(prev, "default") && i + 1 < count && !format_tok_eq(tokens[i + 1], "}")) {
            bool is_stmt_head = format_tok_eq(tokens[0], "func") || format_tok_eq(tokens[0], "if") ||
                                format_tok_eq(tokens[0], "for") || format_tok_eq(tokens[0], "switch") ||
                                format_tok_eq(tokens[0], "type") || format_tok_eq(tokens[0], "else") ||
                                format_tok_eq(tokens[0], "export");
            if (!is_stmt_head) {
                return false;
            }
        }
        return true;
    }
    if (format_tok_eq(prev, "{") || format_tok_eq(curr, "}")) {
        return false;
    }
    if (format_tok_eq(prev, ",")) {
        return true;
    }
    if (format_tok_eq(prev, ";")) {
        return true;
    }
    if (format_is_assign_or_spaced_op(curr) || format_is_assign_or_spaced_op(prev)) {
        return true;
    }
    if (format_tok_eq(curr, "-")) {
        return !format_prev_allows_unary(i >= 2, i >= 2 ? tokens[i - 2] : prev) ||
               !(format_tok_eq(prev, "(") || format_tok_eq(prev, "[") || format_tok_eq(prev, "{"));
    }
    if (format_tok_eq(prev, "-")) {
        return !format_prev_allows_unary(i >= 2, i >= 2 ? tokens[i - 2] : prev);
    }
    if (format_tok_eq(curr, "&")) {
        return true;
    }
    if (format_tok_eq(prev, "&")) {
        return !format_prev_allows_unary(i >= 2, i >= 2 ? tokens[i - 2] : prev);
    }
    if (format_tok_eq(curr, "*")) {
        if (format_tok_eq(prev, "*")) {
            return false;
        }
        return true;
    }
    if (format_tok_eq(prev, "*")) {
        return !is_pointer_type_star(tokens, count, i - 1);
    }
    if (format_tok_eq(prev, "]")) {
        if (curr.kind == FT_WORD || format_tok_eq(curr, "*") || format_tok_eq(curr, "?*") || format_tok_eq(curr, "[")) {
            bool is_type_prefix = false;
            for (int k = i - 2; k >= 0; k--) {
                if (format_tok_eq(tokens[k], "[")) {
                    if (k == 0 || format_tok_eq(tokens[k - 1], "(") || format_tok_eq(tokens[k - 1], ",") ||
                        format_tok_eq(tokens[k - 1], "=") || format_tok_eq(tokens[k - 1], ":") ||
                        format_tok_eq(tokens[k - 1], "]") || format_tok_eq(tokens[k - 1], "*") ||
                        tokens[k - 1].kind == FT_WORD) {
                        is_type_prefix = k + 1 == i - 1 || (k > 0 && (format_tok_eq(tokens[k - 1], "var") ||
                            (k >= 2 && format_tok_eq(tokens[k - 2], "var")) ||
                            (k >= 1 && tokens[k - 1].kind == FT_WORD && (format_tok_eq(tokens[0], "var") ||
                                format_tok_eq(tokens[0], "func") || format_tok_eq(tokens[0], "type") ||
                                (count >= 2 && tokens[0].kind == FT_WORD && k == 1)))));
                    }
                    break;
                }
            }
            return !is_type_prefix;
        }
        return true;
    }
    return true;
#endif
}
