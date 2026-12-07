#include "lib/fmt/jstr/jstr.h"

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    CONTROL_CHARACTER_LIMIT = 0x20,
    HEX_DIGIT_BITS = 4,
    ESCAPE_HEX_DIGITS = 4,
    ESCAPE_PREFIX_LENGTH = 2,
    UNICODE_ESCAPE_LENGTH = ESCAPE_PREFIX_LENGTH + ESCAPE_HEX_DIGITS,
    THIRD_BYTE_AT = 2,
    FOURTH_BYTE_AT = 3,
    SIMPLE_ESCAPE_LENGTH = 2
};

/* Cursor over the input. */
typedef struct jstr_cur_t {
    const unsigned char *s;
    size_t n;
    size_t i;
    size_t max;
    size_t err;
} jstr_cur_t;

/* The input byte at pos, or NULL at and past the end. */
static const unsigned char *byte_at(const jstr_cur_t *p, size_t pos) { return pos < p->n ? p->s + pos : NULL; }

static bool byte_is(const jstr_cur_t *p, size_t pos, unsigned char ch) {
    const unsigned char *b = byte_at(p, pos);
    return b != NULL && *b == ch;
}

static jstr_err_t fail(jstr_cur_t *p, jstr_err_t e, size_t off) {
    p->err = off;
    return e;
}

/* Hex value of the 4 digits at pos. Returns SIZE_MAX when valid, else the offset of the first bad digit; at
 * the end of the input that is p->n (pos <= p->n on entry). */
static size_t hex4(const jstr_cur_t *p, size_t pos, uint32_t *cp) {
    uint32_t v = 0;
    size_t k;
    const unsigned char *b;
    for (k = 0; k < ESCAPE_HEX_DIGITS; k++) {
        b = byte_at(p, pos + k);
        if (b == NULL || core_parse_hex_nibble((char)*b) < 0) {
            return pos + k;
        }
        v = (v << HEX_DIGIT_BITS) | (uint32_t)core_parse_hex_nibble((char)*b);
    }
    *cp = v;
    return SIZE_MAX;
}

static void put(char *dst, size_t at, unsigned char c) {
    if (dst != NULL) {
        dst[at] = (char)c;
    }
}

/* Writes code point cp as UTF-8 at dst[at]; returns the byte count. */
static size_t put_cp(char *dst, size_t at, uint32_t cp) {
    if (cp < UTF8_ONE_BYTE_LIMIT) {
        put(dst, at, (unsigned char)cp);
        return 1;
    }
    if (cp < UTF8_TWO_BYTE_LIMIT) {
        put(dst, at, (unsigned char)(UTF8_TWO_BYTE_LEAD | (cp >> UTF8_CONTINUATION_BITS)));
        put(dst, at + 1, (unsigned char)(UTF8_CONTINUATION | (cp & UTF8_CONTINUATION_MASK)));
        return UTF8_MULTIBYTE_MIN_LENGTH;
    }
    if (cp < UNICODE_SUPPLEMENTARY_FIRST) {
        put(dst, at, (unsigned char)(UTF8_THREE_BYTE_LEAD | (cp >> UTF8_TWO_CONTINUATIONS_BITS)));
        put(dst, at + 1, (unsigned char)(UTF8_CONTINUATION | ((cp >> UTF8_CONTINUATION_BITS) & UTF8_CONTINUATION_MASK)));
        put(dst, at + THIRD_BYTE_AT, (unsigned char)(UTF8_CONTINUATION | (cp & UTF8_CONTINUATION_MASK)));
        return UTF8_BMP_MAX_LENGTH;
    }
    put(dst, at, (unsigned char)(UTF8_FOUR_BYTE_LEAD | (cp >> UTF8_THREE_CONTINUATIONS_BITS)));
    put(dst, at + 1, (unsigned char)(UTF8_CONTINUATION | ((cp >> UTF8_TWO_CONTINUATIONS_BITS) & UTF8_CONTINUATION_MASK)));
    put(dst, at + THIRD_BYTE_AT, (unsigned char)(UTF8_CONTINUATION | ((cp >> UTF8_CONTINUATION_BITS) & UTF8_CONTINUATION_MASK)));
    put(dst, at + FOURTH_BYTE_AT, (unsigned char)(UTF8_CONTINUATION | (cp & UTF8_CONTINUATION_MASK)));
    return UTF8_MAX_LENGTH;
}

/* A well-formed "\uDC00..\uDFFF" escape at pos? */
static bool low_escape_at(const jstr_cur_t *p, size_t pos, uint32_t *lo) {
    if (!byte_is(p, pos, '\\') || !byte_is(p, pos + 1, 'u')) {
        return false;
    }
    if (hex4(p, pos + ESCAPE_PREFIX_LENGTH, lo) != SIZE_MAX) {
        return false;
    }
    return *lo >= UTF16_LOW_SURROGATE_FIRST && *lo <= UTF16_LOW_SURROGATE_LAST;
}

/* \uXXXX with p->i at the backslash. Appends at dst[*o]. */
static jstr_err_t esc_unicode(jstr_cur_t *p, char *dst, size_t *o) {
    size_t b = p->i, pos = b + UNICODE_ESCAPE_LENGTH, bad;
    uint32_t cp, lo;
    bad = hex4(p, b + ESCAPE_PREFIX_LENGTH, &cp);
    if (bad != SIZE_MAX) {
        return fail(p, JSTR_E_SYNTAX, bad);
    }
    if (cp >= UTF16_HIGH_SURROGATE_FIRST && cp <= UTF16_HIGH_SURROGATE_LAST) {
        if (!low_escape_at(p, pos, &lo)) {
            return fail(p, JSTR_E_UTF8, b);
        }
        cp = UNICODE_SUPPLEMENTARY_FIRST + ((cp & UTF16_SURROGATE_PAYLOAD_MASK) << UTF16_SURROGATE_PAYLOAD_BITS) + (lo & UTF16_SURROGATE_PAYLOAD_MASK);
        pos += UNICODE_ESCAPE_LENGTH;
    } else if (cp >= UTF16_LOW_SURROGATE_FIRST && cp <= UTF16_LOW_SURROGATE_LAST) {
        return fail(p, JSTR_E_UTF8, b);
    }
    *o += put_cp(dst, *o, cp);
    p->i = pos;
    return JSTR_OK;
}

/* Simple one-letter escape: the decoded byte, or 0 when c is not one. */
static unsigned char simple_escape(unsigned char c) {
    switch (c) {
    case '"': return '"';
    case '\\': return '\\';
    case '/': return '/';
    case 'b': return '\b';
    case 'f': return '\f';
    case 'n': return '\n';
    case 'r': return '\r';
    case 't': return '\t';
    default: return 0;
    }
}

static jstr_err_t esc(jstr_cur_t *p, char *dst, size_t *o) {
    size_t b = p->i;
    const unsigned char *c = byte_at(p, b + 1);
    unsigned char r;
    if (c == NULL) {
        return fail(p, JSTR_E_SYNTAX, b + 1);
    }
    if (*c == 'u') {
        return esc_unicode(p, dst, o);
    }
    r = simple_escape(*c);
    if (r == 0) {
        return fail(p, JSTR_E_SYNTAX, b + 1);
    }
    put(dst, *o, r);
    *o += 1;
    p->i = b + SIMPLE_ESCAPE_LENGTH;
    return JSTR_OK;
}

/* One non-quote step of a string at p->i. */
static jstr_err_t str_step(jstr_cur_t *p, char *dst, size_t *o) {
    unsigned char c = p->s[p->i];
    size_t len, k;
    if (c == '\\') {
        return esc(p, dst, o);
    }
    if (c < CONTROL_CHARACTER_LIMIT) {
        return fail(p, JSTR_E_SYNTAX, p->i);
    }
    len = json_utf8_seq_len(p->s + p->i, p->n - p->i);
    if (len == 0) {
        return fail(p, JSTR_E_UTF8, p->i);
    }
    for (k = 0; k < len; k++) {
        put(dst, *o + k, p->s[p->i + k]);
    }
    *o += len;
    p->i += len;
    return JSTR_OK;
}

jstr_err_t jstr_decode(jstr_span_t in, size_t start, size_t max_len, char *dst, jstr_result_t *res) {
    jstr_cur_t c = {.s = in.s, .n = in.n, .i = start, .max = max_len};
    jstr_cur_t *p = &c;
    size_t o = 0;
    jstr_err_t e;
    p->i++;
    for (;;) {
        if (p->i >= p->n) {
            e = fail(p, JSTR_E_SYNTAX, p->n);
        } else if (p->s[p->i] == '"') {
            res->end = p->i + 1;
            res->out_len = o;
            return JSTR_OK;
        } else {
            e = str_step(p, dst, &o);
            if (e == JSTR_OK && o > p->max) {
                e = fail(p, JSTR_E_LIMIT, start);
            }
        }
        if (e != JSTR_OK) {
            res->err = p->err;
            return e;
        }
    }
}
