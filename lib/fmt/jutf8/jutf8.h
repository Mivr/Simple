/* lib/fmt/jutf8/jutf8.h: strict UTF-8 sequence check (json_utf8_seq_len) shared by jdom (parser) and jw (writer),
 * which must not depend on each other.
 * Level L3. Deps: none (std only). */
#ifndef LIB_FMT_JUTF8_JUTF8_H
#define LIB_FMT_JUTF8_JUTF8_H

#include <stddef.h>

enum {
    UTF8_ONE_BYTE_LIMIT = 0x80,
    UTF8_TWO_BYTE_LIMIT = 0x800,
    UNICODE_SUPPLEMENTARY_FIRST = 0x10000,
    UTF8_CONTINUATION = 0x80,
    UTF8_CONTINUATION_MASK = 0x3F,
    UTF8_CONTINUATION_LAST = UTF8_CONTINUATION | UTF8_CONTINUATION_MASK,
    UTF8_CONTINUATION_BITS = 6,
    UTF8_TWO_CONTINUATIONS_BITS = 2 * UTF8_CONTINUATION_BITS,
    UTF8_THREE_CONTINUATIONS_BITS = 3 * UTF8_CONTINUATION_BITS,
    UTF8_TWO_BYTE_LEAD = 0xC0,
    UTF8_TWO_BYTE_LEAD_FIRST = 0xC2,
    UTF8_TWO_BYTE_LEAD_LAST = 0xDF,
    UTF8_THREE_BYTE_LEAD = 0xE0,
    UTF8_THREE_BYTE_LEAD_LAST = 0xEF,
    UTF8_SURROGATE_LEAD = 0xED,
    UTF8_FOUR_BYTE_LEAD = 0xF0,
    UTF8_FOUR_BYTE_LEAD_LAST = 0xF4,
    UTF8_MULTIBYTE_MIN_LENGTH = 2,
    UTF8_BMP_MAX_LENGTH = 3,
    UTF8_MAX_LENGTH = 4,
    UTF16_HIGH_SURROGATE_FIRST = 0xD800,
    UTF16_HIGH_SURROGATE_LAST = 0xDBFF,
    UTF16_LOW_SURROGATE_FIRST = 0xDC00,
    UTF16_LOW_SURROGATE_LAST = 0xDFFF,
    UTF16_SURROGATE_PAYLOAD_BITS = 10,
    UTF16_SURROGATE_PAYLOAD_MASK = 0x3FF
};

/* Length (1..4) of the valid UTF-8 sequence starting at p[0], looking at no more than n bytes; 0 when the
 * sequence is malformed, truncated, overlong, a surrogate, or above U+10FFFF. p is non-NULL and n >= 1. */
size_t json_utf8_seq_len(const unsigned char *p, size_t n);

#endif
