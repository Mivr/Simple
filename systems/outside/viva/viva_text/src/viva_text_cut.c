#include <string.h>

#include "systems/outside/viva/viva_text/viva_text.h"

enum { CONTROL_END = 0x20, DELETE_BYTE = 0x7F, CONTINUATION_MASK = 0xC0, CONTINUATION_BYTE = 0x80 };

size_t viva_text_cut(core_str_t text, size_t cap) {
    size_t position;
    if (text.ptr == NULL) return 0;
    if (text.len <= cap) return text.len;
    position = cap;
    while (position > 0 && ((unsigned char)text.ptr[position] & CONTINUATION_MASK) == CONTINUATION_BYTE) position--;
    return position;
}

size_t viva_text_clean_copy(core_str_t text, char *out, size_t cap, bool *cut) {
    size_t keep = viva_text_cut(text, cap);
    memset(out, 0, cap);
    for (size_t place = 0; place < keep; place++) {
        unsigned char byte = 0;
        memcpy(&byte, text.ptr + place, 1);
        out[place] = text.ptr[place];
        if (byte < CONTROL_END || byte == DELETE_BYTE) out[place] = ' ';
    }
    *cut = keep < text.len;
    return keep;
}
