/* lib/fmt/httpchunk/src/chunk.c: the chunk-size-line step of the response parser (see httpchunk.h). */
#include "lib/fmt/httpchunk/httpchunk.h"

#include <limits.h>

enum { HEX_LETTER_VALUE_FIRST = 10, HEX_DIGIT_BITS = 4, SIZE_BITS = sizeof(uint64_t) * CHAR_BIT, TOP_DIGIT_SHIFT = SIZE_BITS - HEX_DIGIT_BITS };

/* Value of a hex digit, or -1. */
static int hex_val(unsigned char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + HEX_LETTER_VALUE_FIRST;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + HEX_LETTER_VALUE_FIRST;
    }
    return -1;
}

static bool ext_ok(const unsigned char *s, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if ((s[i] < HTTP_CONTROL_LIMIT && s[i] != '\t') || s[i] == HTTP_DELETE_CHARACTER) {
            return false;
        }
    }
    return true;
}

http_status_t http_chunk_size_line(http_parser_t *p, size_t n) {
    const unsigned char *l = p->line;
    uint64_t v = 0;
    size_t i = 0;
    while (i < n && hex_val(l[i]) >= 0) {
        if ((v >> TOP_DIGIT_SHIFT) != 0u) {
            return HTTP_E_CHUNK;
        }
        v = (v << HEX_DIGIT_BITS) | (uint64_t)hex_val(l[i]);
        i++;
    }
    if (i == 0 || (i < n && (l[i] != ';' || !ext_ok(l + i + 1, n - i - 1)))) {
        return HTTP_E_CHUNK;
    }
    p->remaining = v;
    p->state = v == 0 ? HTTP_ST_TRAILERS : HTTP_ST_CHUNK_DATA;
    return HTTP_OK;
}
