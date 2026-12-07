#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/claims/src/internal.h"

enum {
    LETTERS = 26,
    DIGITS_START = 2 * LETTERS,
    DASH_SEXTET = 62,
    UNDERSCORE_SEXTET = 63,
    SEXTET_BITS = 6,
    BYTE_BITS = 8,
    GROUP_CHARS = 4,
    GROUP_BYTES = 3,
    UNUSED_BITS_AFTER_TWO_CHARS = 0x0F,
    UNUSED_BITS_AFTER_THREE_CHARS = 0x03,
    ONE_BYTE_TAIL_CHARS = 2,
    TWO_BYTE_TAIL_CHARS = 3
};

_Static_assert(CLAIMS_TOKEN_MAX / GROUP_CHARS * GROUP_BYTES <= CLAIMS_SEGMENT_MAX,
               "every segment of a token that fits decodes into CLAIMS_SEGMENT_MAX bytes");
_Static_assert(CLAIMS_SCRATCH_BYTES == 2 * CLAIMS_SEGMENT_MAX, "scratch holds the segment and the string scratch");

uint8_t claims_sextet(uint8_t byte) {
    if (byte >= 'A' && byte <= 'Z') {
        return (uint8_t)(byte - 'A');
    }
    if (byte >= 'a' && byte <= 'z') {
        return (uint8_t)(byte - 'a' + LETTERS);
    }
    if (byte >= '0' && byte <= '9') {
        return (uint8_t)(byte - '0' + DIGITS_START);
    }
    if (byte == '-') {
        return DASH_SEXTET;
    }
    return byte == '_' ? UNDERSCORE_SEXTET : CLAIMS_NOT_SEXTET;
}

static uint8_t unused_bits_mask(size_t text_len) {
    size_t tail = text_len % GROUP_CHARS;
    if (tail == ONE_BYTE_TAIL_CHARS) {
        return UNUSED_BITS_AFTER_TWO_CHARS;
    }
    return tail == TWO_BYTE_TAIL_CHARS ? UNUSED_BITS_AFTER_THREE_CHARS : 0;
}

static bool text_is_base64url(core_str_t text) {
    uint8_t last = 0;
    if (text.len % GROUP_CHARS == 1) {
        return false;
    }
    for (size_t at = 0; at < text.len; at++) {
        last = claims_sextet((uint8_t)text.ptr[at]);
        if (last == CLAIMS_NOT_SEXTET) {
            return false;
        }
    }
    return (last & unused_bits_mask(text.len)) == 0;
}

static size_t decoded_len(size_t text_len) {
    size_t tail = text_len % GROUP_CHARS;
    return text_len / GROUP_CHARS * GROUP_BYTES + (tail == 0 ? 0 : tail - 1);
}

static void decode_into(core_str_t text, uint8_t *out) {
    uint32_t bits = 0;
    unsigned held = 0;
    size_t written = 0;
    for (size_t at = 0; at < text.len; at++) {
        bits = (bits << SEXTET_BITS) | claims_sextet((uint8_t)text.ptr[at]);
        held += SEXTET_BITS;
        if (held >= BYTE_BITS) {
            held -= BYTE_BITS;
            out[written++] = (uint8_t)(bits >> held);
            bits &= (1u << held) - 1u;
        }
    }
}

claims_rc_t claims_decode(core_str_t text, uint8_t *out, size_t cap, size_t *len) {
    size_t needed;
    if (len == NULL) {
        return CLAIMS_E_ARG;
    }
    *len = 0;
    if ((out == NULL && cap > 0) || (text.ptr == NULL && text.len > 0)) {
        return CLAIMS_E_ARG;
    }
    if (!text_is_base64url(text)) {
        return CLAIMS_E_BASE64;
    }
    needed = decoded_len(text.len);
    if (needed > cap) {
        return CLAIMS_E_TOO_SMALL;
    }
    decode_into(text, out);
    *len = needed;
    return CLAIMS_OK;
}
