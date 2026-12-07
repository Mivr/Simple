#include "lib/fmt/jutf8/jutf8.h"

#include <stdbool.h>

enum {
    NOT_OVERLONG_THREE_BYTE_SECOND_FIRST = 0xA0,
    NOT_SURROGATE_SECOND_LAST = 0x9F,
    NOT_OVERLONG_FOUR_BYTE_SECOND_FIRST = 0x90,
    UNICODE_MAX_SECOND_LAST = 0x8F
};

static bool cont(unsigned char c, unsigned char lo, unsigned char hi) { return c >= lo && c <= hi; }

/* Required length and the allowed range of the second byte for lead byte c; len 0 when c cannot lead. */
static size_t lead_info(unsigned char c, unsigned char *lo, unsigned char *hi) {
    *lo = UTF8_CONTINUATION;
    *hi = UTF8_CONTINUATION_LAST;
    if (c < UTF8_ONE_BYTE_LIMIT) {
        return 1;
    }
    if (c >= UTF8_TWO_BYTE_LEAD_FIRST && c <= UTF8_TWO_BYTE_LEAD_LAST) {
        return UTF8_MULTIBYTE_MIN_LENGTH;
    }
    if (c >= UTF8_THREE_BYTE_LEAD && c <= UTF8_THREE_BYTE_LEAD_LAST) {
        *lo = (c == UTF8_THREE_BYTE_LEAD) ? NOT_OVERLONG_THREE_BYTE_SECOND_FIRST : UTF8_CONTINUATION;
        *hi = (c == UTF8_SURROGATE_LEAD) ? NOT_SURROGATE_SECOND_LAST : UTF8_CONTINUATION_LAST;
        return UTF8_BMP_MAX_LENGTH;
    }
    if (c >= UTF8_FOUR_BYTE_LEAD && c <= UTF8_FOUR_BYTE_LEAD_LAST) {
        *lo = (c == UTF8_FOUR_BYTE_LEAD) ? NOT_OVERLONG_FOUR_BYTE_SECOND_FIRST : UTF8_CONTINUATION;
        *hi = (c == UTF8_FOUR_BYTE_LEAD_LAST) ? UNICODE_MAX_SECOND_LAST : UTF8_CONTINUATION_LAST;
        return UTF8_MAX_LENGTH;
    }
    return 0;
}

size_t json_utf8_seq_len(const unsigned char *p, size_t n) {
    unsigned char lo, hi;
    size_t len, k;
    len = lead_info(p[0], &lo, &hi);
    if (len == 0 || len > n) {
        return 0;
    }
    if (len >= UTF8_MULTIBYTE_MIN_LENGTH && !cont(p[1], lo, hi)) {
        return 0;
    }
    for (k = UTF8_MULTIBYTE_MIN_LENGTH; k < len; k++) {
        if (!cont(p[k], UTF8_CONTINUATION, UTF8_CONTINUATION_LAST)) {
            return 0;
        }
    }
    return len;
}
