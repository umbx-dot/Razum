#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_utf16(TextBuffer *data, const char *text, size_t length) {
    if (length > ENCODER_WINDOWS_LITERAL_LIMIT - 2) {
        return false;
    }
    unsigned char wide[2 * ENCODER_WINDOWS_LITERAL_LIMIT];
    size_t used = 0;
    for (size_t at = 0; at < length; ) {
        const unsigned char lead = (unsigned char)text[at++];
        uint32_t value = lead;
        unsigned tail = 0;
        uint32_t minimum = 0;
        if (lead >= 0xc2 && lead <= 0xdf) {
            value = lead & 0x1f;
            tail = 1;
            minimum = 0x80;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            value = lead & 0x0f;
            tail = 2;
            minimum = 0x800;
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            value = lead & 7;
            tail = 3;
            minimum = 0x10000;
        } else if (lead >= 0x80) {
            return false;
        }
        if (tail > length - at) {
            return false;
        }
        for (unsigned index = 0; index < tail; index++) {
            unsigned char next = (unsigned char)text[at++];
            if ((next & 0xc0) != 0x80) {
                return false;
            }
            value = (value << 6) | (next & 0x3f);
        }
        if (value < minimum || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff)) {
            return false;
        }
        if (value >= 0x10000) {
            value -= 0x10000;
            uint32_t high = 0xd800 | (value >> 10);
            wide[used++] = (unsigned char)high;
            wide[used++] = (unsigned char)(high >> 8);
            value = 0xdc00 | (value & 0x3ff);
        }
        wide[used++] = (unsigned char)value;
        wide[used++] = (unsigned char)(value >> 8);
    }
    wide[used++] = 13;
    wide[used++] = 0;
    wide[used++] = 10;
    wide[used++] = 0;
    text_append_bytes(data, (const char *)wide, used);
    return true;
}
#endif
