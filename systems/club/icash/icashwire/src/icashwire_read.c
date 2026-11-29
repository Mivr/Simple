#include <string.h>

#include "systems/club/icash/icashwire/src/icashwire_internal.h"

bool icash_reader_open(icash_reader_t *reader, core_str_t body, char *scratch) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = ICASH_JSON_DEPTH;
    limits.skip_overlong = true;
    if (body.ptr == NULL && body.len > 0) return false;
    if (!jpull_init(&reader->pull, scratch, ICASH_STRING_MAX_BYTES, &limits)) return false;
    return jpull_feed(&reader->pull, body, true);
}

jpull_kind_t icash_reader_next(icash_reader_t *reader) {
    jpull_kind_t kind = jpull_next(&reader->pull, &reader->tok);
    return kind == JP_NEED_MORE ? JP_ERROR : kind;
}

static bool opens(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

bool icash_reader_skip(icash_reader_t *reader, jpull_kind_t first) {
    size_t depth = opens(first) ? 1 : 0;
    while (depth > 0) {
        jpull_kind_t kind = icash_reader_next(reader);
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (opens(kind)) depth++;
        if (kind == JP_END_OBJ || kind == JP_END_ARR) depth--;
    }
    return first != JP_ERROR && first != JP_END && first != JP_END_OBJ && first != JP_END_ARR;
}

uint8_t icash_key_index(const jpull_tok_t *tok, const char *const *keys, uint8_t n_keys) {
    uint8_t index;
    if (tok->overlong) return n_keys;
    for (index = 0; index < n_keys; index++) {
        if (icash_text_is(tok->text, keys[index])) return index;
    }
    return n_keys;
}

static bool scalar_text(const icash_reader_t *reader, jpull_kind_t kind, core_str_t *text) {
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->tok.overlong) return false;
    *text = reader->tok.text;
    return true;
}

bool icash_value_u32(const icash_reader_t *reader, jpull_kind_t kind, bool zero_ok, uint32_t *value) {
    core_str_t text;
    uint32_t parsed;
    if (kind == JP_NULL && zero_ok) {
        *value = 0;
        return true;
    }
    if (!scalar_text(reader, kind, &text) || !icash_digits_u32(text, &parsed) || (!zero_ok && parsed == 0)) return false;
    *value = parsed;
    return true;
}

bool icash_value_cents(const icash_reader_t *reader, jpull_kind_t kind, int64_t *cents) {
    core_str_t text;
    return scalar_text(reader, kind, &text) && icash_cents(text, cents);
}

bool icash_value_string(const icash_reader_t *reader, jpull_kind_t kind, core_str_t *text) {
    if (kind != JP_STRING || reader->tok.overlong) return false;
    *text = reader->tok.text;
    return true;
}
