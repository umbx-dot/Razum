#include "codegen/assembly_macros.h"
#include "codegen/codegen.h"

#include <string.h>

static bool whitespace(char value) {
    return value == ' ' || value == '\t' || value == '\r';
}

static bool paste_operator(const char *text, const char *end) {
    return end - text >= 2 && text[0] == '%' && text[1] == '+';
}

static size_t restore_formal(TextBuffer *text, size_t offset, const AssemblyTokenSpan *formals, int arity, size_t limit) {
    int index = (unsigned char)text->data[offset] - ASSEMBLY_FORMAL_FIRST;
    if (index < 0 || index >= arity) {
        return 1;
    }
    AssemblyTokenSpan formal = formals[index];
    size_t added = formal.length - 1;
    if (text->length > limit || added > limit - text->length) {
        return 0;
    }
    size_t tail = text->length - offset - 1;
    text_append_bytes(text, formal.text, added);
    memmove(text->data + offset + formal.length, text->data + offset + 1, tail);
    memcpy(text->data + offset, formal.text, formal.length);
    return formal.length;
}

bool paste_assembly_tokens(TextBuffer *text, size_t start, const AssemblyTokenSpan *formals, int arity, bool *pasted) {
    char *line = text->data + start;
    char *end = text->data + text->length;
    *pasted = false;
    for (char *at = line; at < end && *at != ';';) {
        if (*at == '\'' || *at == '"' || *at == '`') {
            at = (char *)assembly_quote_end(at, end);
            if (at == NULL) {
                return false;
            }
        } else if (paste_operator(at, end)) {
            char *left = at;
            char *right = at + 2;
            if (right < end && *right >= '0' && *right <= '9') {
                return false;
            }
            while (left > line && whitespace(left[-1])) {
                left--;
            }
            while (right < end && whitespace(*right)) {
                right++;
            }
            if (left == line || right == end || *right == ';' || paste_operator(right, end)) {
                return false;
            }
            if (arity > 0) {
                size_t left_offset = (size_t)(left - text->data);
                size_t right_offset = (size_t)(right - text->data);
                size_t limit = start + ASSEMBLY_MACRO_BYTES;
                if (restore_formal(text, right_offset, formals, arity, limit) == 0) {
                    return false;
                }
                size_t left_width = restore_formal(text, left_offset - 1, formals, arity, limit);
                if (left_width == 0) {
                    return false;
                }
                size_t extra = left_width - 1;
                line = text->data + start;
                end = text->data + text->length;
                left = text->data + left_offset + extra;
                right = text->data + right_offset + extra;
            }
            memmove(left, right, (size_t)(end - right) + 1);
            size_t removed = (size_t)(right - left);
            text->length -= removed;
            end -= removed;
            at = left;
            *pasted = true;
        } else {
            at++;
        }
    }
    return true;
}
