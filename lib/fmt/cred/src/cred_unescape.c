#include "lib/base/core/parse.h"
#include "lib/fmt/cred/src/cred_index.h"
#include "lib/fmt/cred/src/cred_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    ESCAPE_BYTES = 6,
    PAIR_BYTES = 12,
    HEX_DIGITS = 4,
    NO_UNIT = -1,
    HIGH_FIRST = 0xD800,
    LOW_FIRST = 0xDC00,
    LOW_LAST = 0xDFFF,
    PLANE_START = 0x10000,
    ONE_BYTE_END = 0x80,
    TWO_BYTE_END = 0x800,
    SIX_BITS = 0x3F,
    CONTINUATION = 0x80
};

static int simple_escape(char kind) {
    switch (kind) {
    case '"':
    case '\\':
    case '/':
        return (unsigned char)kind;
    case 'b':
        return '\b';
    case 'f':
        return '\f';
    case 'n':
        return '\n';
    case 'r':
        return '\r';
    case 't':
        return '\t';
    default:
        return NO_UNIT;
    }
}

static int32_t code_unit_at(core_str_t text, uint64_t offset) {
    int32_t value = 0;
    if (text.len - offset < ESCAPE_BYTES || text.ptr[offset] != '\\' || text.ptr[offset + 1] != 'u') {
        return NO_UNIT;
    }
    for (uint64_t index = CRED_ESCAPE_DIGITS_FROM; index < CRED_ESCAPE_DIGITS_FROM + HEX_DIGITS; index++) {
        int digit = core_parse_hex_nibble(text.ptr[offset + index]);
        if (digit < 0) {
            return NO_UNIT;
        }
        value = value * CRED_HEX_BASE + digit;
    }
    return value;
}

static void put_byte(cred_unit *unit, uint32_t byte) {
    unit->bytes[unit->count] = (unsigned char)byte;
    unit->count++;
}

static void encode_point(cred_unit *unit, uint32_t point) {
    unit->count = 0;
    if (point < ONE_BYTE_END) {
        put_byte(unit, point);
        return;
    }
    if (point < TWO_BYTE_END) {
        put_byte(unit, UTF8_TWO_BYTE_LEAD | point >> UTF8_CONTINUATION_BITS);
    } else if (point < PLANE_START) {
        put_byte(unit, UTF8_THREE_BYTE_LEAD | point >> UTF8_TWO_CONTINUATIONS_BITS);
        put_byte(unit, CONTINUATION | (point >> UTF8_CONTINUATION_BITS & SIX_BITS));
    } else {
        put_byte(unit, UTF8_FOUR_BYTE_LEAD | point >> UTF8_THREE_CONTINUATIONS_BITS);
        put_byte(unit, CONTINUATION | (point >> UTF8_TWO_CONTINUATIONS_BITS & SIX_BITS));
        put_byte(unit, CONTINUATION | (point >> UTF8_CONTINUATION_BITS & SIX_BITS));
    }
    put_byte(unit, CONTINUATION | (point & SIX_BITS));
}

static uint64_t surrogate_pair(core_str_t text, uint64_t offset, int32_t high, cred_unit *unit) {
    int32_t low = code_unit_at(text, offset + ESCAPE_BYTES);
    if (high >= LOW_FIRST || low < LOW_FIRST || low > LOW_LAST) {
        return 1;
    }
    encode_point(unit, (uint32_t)(PLANE_START + ((high - HIGH_FIRST) << UTF16_SURROGATE_PAYLOAD_BITS) + (low - LOW_FIRST)));
    return PAIR_BYTES;
}

static uint64_t unicode_escape(core_str_t text, uint64_t offset, cred_unit *unit) {
    int32_t first = code_unit_at(text, offset);
    if (first < 0) {
        return 1;
    }
    if (first >= HIGH_FIRST && first <= LOW_LAST) {
        return surrogate_pair(text, offset, first, unit);
    }
    encode_point(unit, (uint32_t)first);
    return ESCAPE_BYTES;
}

uint64_t cred_unit_read(core_str_t text, uint64_t offset, cred_unit *unit) {
    int simple;
    unit->count = 1;
    unit->bytes[0] = (unsigned char)text.ptr[offset];
    if (text.ptr[offset] != '\\' || text.len - offset < CRED_SHORT_ESCAPE_BYTES) {
        return 1;
    }
    simple = simple_escape(text.ptr[offset + 1]);
    if (simple != NO_UNIT) {
        unit->bytes[0] = (unsigned char)simple;
        return CRED_SHORT_ESCAPE_BYTES;
    }
    return unicode_escape(text, offset, unit);
}
