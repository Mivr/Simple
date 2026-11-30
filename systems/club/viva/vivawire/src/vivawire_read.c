#include <string.h>

#include "systems/club/viva/vivawire/src/vivawire_internal.h"

enum { CURRENCY_MAX = 999 };

bool viva_reader_open(viva_reader_t *reader, core_str_t body, char *scratch) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = VIVA_JSON_DEPTH;
    limits.skip_overlong = true;
    if (body.ptr == NULL && body.len > 0) return false;
    if (!jpull_init(&reader->pull, scratch, VIVA_STRING_MAX_BYTES, &limits)) return false;
    return jpull_feed(&reader->pull, body, true);
}

jpull_kind_t viva_reader_next(viva_reader_t *reader) {
    jpull_kind_t kind = jpull_next(&reader->pull, &reader->tok);
    return kind == JP_NEED_MORE ? JP_ERROR : kind;
}

static bool opens(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

bool viva_reader_skip(viva_reader_t *reader, jpull_kind_t first) {
    size_t depth = opens(first) ? 1 : 0;
    if (first == JP_ERROR || first == JP_END || first == JP_END_OBJ || first == JP_END_ARR || first == JP_KEY) {
        return false;
    }
    while (depth > 0) {
        jpull_kind_t kind = viva_reader_next(reader);
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (opens(kind)) depth++;
        if (kind == JP_END_OBJ || kind == JP_END_ARR) depth--;
    }
    return true;
}

uint8_t viva_key_index(const jpull_tok_t *tok, const char *const *keys, uint8_t n_keys) {
    uint8_t index;
    if (tok->overlong) return n_keys;
    for (index = 0; index < n_keys; index++) {
        if (viva_text_is(tok->text, keys[index])) return index;
    }
    return n_keys;
}

static bool scalar_text(const viva_reader_t *reader, jpull_kind_t kind, core_str_t *text) {
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->tok.overlong) return false;
    *text = reader->tok.text;
    return true;
}

bool viva_value_u64(const viva_reader_t *reader, jpull_kind_t kind, uint64_t max, uint64_t *value) {
    core_str_t text;
    uint64_t parsed;
    if (!scalar_text(reader, kind, &text) || !viva_digits_u64(text, &parsed) || parsed > max) return false;
    *value = parsed;
    return true;
}

bool viva_value_cents(const viva_reader_t *reader, jpull_kind_t kind, int64_t *cents) {
    core_str_t text;
    return scalar_text(reader, kind, &text) && viva_cents(text, cents);
}

bool viva_value_string(const viva_reader_t *reader, jpull_kind_t kind, core_str_t *text) {
    if (kind != JP_STRING || reader->tok.overlong) return false;
    *text = reader->tok.text;
    return true;
}

bool viva_value_currency(const viva_reader_t *reader, jpull_kind_t kind, uint16_t *currency) {
    uint64_t value;
    if (!viva_value_u64(reader, kind, CURRENCY_MAX, &value) || value == 0) return false;
    *currency = (uint16_t)value;
    return true;
}
