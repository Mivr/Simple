#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

enum { CURRENCY_MOST = 999 };

static const char array_open[] = "[";

static bool reader_start(viva_parse_reader *reader) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = VIVA_PARSE_JSON_DEPTH;
    limits.skip_overlong = true;
    return jpull_init(&reader->pull, reader->text, sizeof reader->text, &limits);
}

static bool feed_rest(viva_parse_reader *reader, core_str_t body, uint32_t offset) {
    jpull_tok_t opened;
    if (!jpull_feed(&reader->pull, (core_str_t){array_open, 1}, false)) return false;
    if (jpull_next(&reader->pull, &opened) != JP_BEGIN_ARR) return false;
    if (jpull_next(&reader->pull, &opened) != JP_NEED_MORE) return false;
    reader->shift = (int64_t)offset - 1;
    return jpull_feed(&reader->pull, (core_str_t){body.ptr + offset, body.len - offset}, true);
}

bool viva_parse_reader_open(viva_parse_reader *reader, core_str_t body, uint32_t offset) {
    reader->shift = 0;
    if (body.ptr == NULL || offset > body.len || !reader_start(reader)) return false;
    if (offset == 0) return jpull_feed(&reader->pull, body, true);
    return feed_rest(reader, body, offset);
}

jpull_kind_t viva_parse_next_token(viva_parse_reader *reader) {
    jpull_kind_t kind = jpull_next(&reader->pull, &reader->tok);
    return kind == JP_NEED_MORE ? JP_ERROR : kind;
}

uint32_t viva_parse_body_offset(const viva_parse_reader *reader) {
    int64_t offset = (int64_t)reader->tok.offset + reader->shift;
    return offset < 0 || offset > VIVA_WALK_BYTES_MAX ? (uint32_t)VIVA_WALK_BYTES_MAX : (uint32_t)offset;
}

static bool opens(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool closes(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

static bool value_start(jpull_kind_t kind) {
    return kind != JP_ERROR && kind != JP_END && kind != JP_KEY && !closes(kind);
}

bool viva_parse_skip(viva_parse_reader *reader, jpull_kind_t first) {
    size_t depth = opens(first) ? 1 : 0;
    if (!value_start(first)) return false;
    while (depth > 0) {
        jpull_kind_t kind = viva_parse_next_token(reader);
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (opens(kind)) depth++;
        if (closes(kind)) depth--;
    }
    return true;
}

uint8_t viva_parse_key_index(const jpull_tok_t *tok, const char *const *keys, uint8_t key_count) {
    if (tok->overlong) return key_count;
    for (uint8_t place = 0; place < key_count; place++) {
        if (core_str_eq(tok->text, core_str_from_cstr(keys[place]))) return place;
    }
    return key_count;
}

static bool scalar_text(const viva_parse_reader *reader, jpull_kind_t kind, core_str_t *text) {
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->tok.overlong) return false;
    *text = reader->tok.text;
    return true;
}

bool viva_parse_value_u64(const viva_parse_reader *reader, jpull_kind_t kind, uint64_t most, uint64_t *value) {
    core_str_t text;
    uint64_t parsed;
    if (!scalar_text(reader, kind, &text) || !viva_parse_digits_u64(text, &parsed) || parsed > most) return false;
    *value = parsed;
    return true;
}

bool viva_parse_value_cents(const viva_parse_reader *reader, jpull_kind_t kind, int64_t *cents) {
    core_str_t text;
    return scalar_text(reader, kind, &text) && viva_parse_cents(text, cents);
}

bool viva_parse_value_string(const viva_parse_reader *reader, jpull_kind_t kind, core_str_t *text) {
    if (kind != JP_STRING || reader->tok.overlong) return false;
    *text = reader->tok.text;
    return true;
}

bool viva_parse_value_currency(const viva_parse_reader *reader, jpull_kind_t kind, uint16_t *currency) {
    uint64_t value;
    if (!viva_parse_value_u64(reader, kind, CURRENCY_MOST, &value) || value == 0) return false;
    *currency = (uint16_t)value;
    return true;
}
