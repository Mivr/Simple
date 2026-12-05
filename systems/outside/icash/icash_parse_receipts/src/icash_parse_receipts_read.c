#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

static const char list_prefix[] = "{\"data\":{\"Data\":[";

static bool reader_init(receipts_reader *reader) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = ICASH_PARSE_RECEIPTS_JSON_DEPTH;
    limits.skip_overlong = true;
    reader->pending.ptr = NULL;
    reader->pending.len = 0;
    return jpull_init(&reader->pull, reader->strings, sizeof reader->strings, &limits);
}

bool icash_parse_receipts_reader_open(receipts_reader *reader, core_str_t body) {
    if (!reader_init(reader) || (body.ptr == NULL && body.len > 0)) return false;
    return jpull_feed(&reader->pull, body, true);
}

uint32_t icash_parse_receipts_prefix_bytes(void) {
    return (uint32_t)(sizeof list_prefix - 1u);
}

static bool after_a_comma(core_str_t body, uint32_t offset) {
    uint32_t position = offset;
    while (position > 0) {
        char byte = body.ptr[--position];
        if (byte != ' ' && byte != '\t' && byte != '\n' && byte != '\r') return byte == ',';
    }
    return false;
}

bool icash_parse_receipts_reader_resume(receipts_reader *reader, core_str_t body, uint32_t offset) {
    core_str_t prefix = {list_prefix, sizeof list_prefix - 1u};
    if (body.ptr == NULL || offset < prefix.len || offset >= body.len || !after_a_comma(body, offset)) return false;
    if (!reader_init(reader) || !jpull_feed(&reader->pull, prefix, false)) return false;
    reader->pending.ptr = body.ptr + offset;
    reader->pending.len = body.len - offset;
    return true;
}

jpull_kind_t icash_parse_receipts_reader_next(receipts_reader *reader) {
    jpull_kind_t kind = jpull_next(&reader->pull, &reader->token);
    if (kind == JP_NEED_MORE && reader->pending.ptr != NULL) {
        core_str_t rest = reader->pending;
        reader->pending.ptr = NULL;
        reader->pending.len = 0;
        if (!jpull_feed(&reader->pull, rest, true)) return JP_ERROR;
        kind = jpull_next(&reader->pull, &reader->token);
    }
    return kind == JP_NEED_MORE ? JP_ERROR : kind;
}

static bool opens(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool closes(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

bool icash_parse_receipts_reader_skip(receipts_reader *reader, jpull_kind_t first) {
    size_t depth = opens(first) ? 1 : 0;
    if (first == JP_ERROR || first == JP_END || closes(first)) return false;
    while (depth > 0) {
        jpull_kind_t kind = icash_parse_receipts_reader_next(reader);
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (opens(kind)) depth++;
        if (closes(kind)) depth--;
    }
    return true;
}

uint8_t icash_parse_receipts_key_index(const jpull_tok_t *token, const char *const *keys, uint8_t count) {
    if (token->overlong) return count;
    for (uint8_t index = 0; index < count; index++) {
        if (icash_parse_receipts_text_is(token->text, keys[index])) return index;
    }
    return count;
}

static bool scalar_text(const receipts_reader *reader, jpull_kind_t kind, core_str_t *text) {
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->token.overlong) return false;
    *text = reader->token.text;
    return true;
}

bool icash_parse_receipts_value_u32(const receipts_reader *reader, jpull_kind_t kind, bool zero_ok, uint32_t *value) {
    core_str_t text;
    uint32_t parsed;
    if (kind == JP_NULL && zero_ok) {
        *value = 0;
        return true;
    }
    if (!scalar_text(reader, kind, &text) || !icash_parse_receipts_digits(text, &parsed)) return false;
    if (!zero_ok && parsed == 0) return false;
    *value = parsed;
    return true;
}

bool icash_parse_receipts_value_cents(const receipts_reader *reader, jpull_kind_t kind, int64_t *cents) {
    core_str_t text;
    return scalar_text(reader, kind, &text) && icash_parse_receipts_cents(text, cents);
}

bool icash_parse_receipts_value_string(const receipts_reader *reader, jpull_kind_t kind, core_str_t *text) {
    if (kind != JP_STRING || reader->token.overlong) return false;
    *text = reader->token.text;
    return true;
}
