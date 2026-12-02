#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

typedef struct {
    uint8_t tag;
    uint32_t size;
    uint32_t length;
    const unsigned char *payload;
    uint64_t value;
} rows_item;

static uint64_t rows_load_le(const unsigned char *place, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t position = width; position > 0; position--) value = (value << 8u) | place[position - 1];
    return value;
}

static bool rows_negative(uint64_t raw) {
    return (raw >> 63u) != 0;
}

static uint64_t rows_magnitude(uint64_t raw) {
    return rows_negative(raw) ? 0u - raw : raw;
}

static uint64_t rows_digits(uint64_t value) {
    uint64_t count = 1;
    for (uint64_t rest = value; rest >= 10u; rest /= 10u) count++;
    return count;
}

static bool rows_item_payload(const unsigned char *place, uint32_t left, uint32_t head_bytes, rows_item *item) {
    if (left < head_bytes) return false;
    item->length = (uint32_t)rows_load_le(place + head_bytes - ROWS_LENGTH_BYTES, ROWS_LENGTH_BYTES);
    item->payload = place + head_bytes;
    item->size = head_bytes + item->length;
    return (uint64_t)item->size <= left;
}

static bool rows_item_number(const unsigned char *place, uint32_t left, rows_item *item) {
    if (left < ROWS_NUMBER_BYTES) return false;
    item->value = rows_load_le(place + 2, ROWS_VALUE_BYTES);
    item->size = ROWS_NUMBER_BYTES;
    return true;
}

static bool rows_item_read(const unsigned char *tail, uint32_t bytes, uint32_t offset, rows_item *item) {
    const unsigned char *place = tail + offset;
    uint32_t left = bytes - offset;
    *item = (rows_item){.tag = place[0]};
    switch (item->tag) {
    case ROWS_TAG_ROW:
        item->size = ROWS_ROW_BYTES;
        return left >= ROWS_ROW_BYTES;
    case ROWS_TAG_LITERAL: return rows_item_payload(place, left, ROWS_LITERAL_HEAD_BYTES, item);
    case ROWS_TAG_TEXT: return rows_item_payload(place, left, ROWS_TEXT_HEAD_BYTES, item);
    case ROWS_TAG_UNSIGNED:
    case ROWS_TAG_SIGNED:
    case ROWS_TAG_CENTS: return rows_item_number(place, left, item);
    default: return false;
    }
}

static uint64_t rows_item_width(const rows_item *item) {
    uint64_t sign = rows_negative(item->value) ? 1u : 0u;
    switch (item->tag) {
    case ROWS_TAG_LITERAL:
    case ROWS_TAG_TEXT: return item->length;
    case ROWS_TAG_UNSIGNED: return rows_digits(item->value);
    case ROWS_TAG_SIGNED: return sign + rows_digits(rows_magnitude(item->value));
    case ROWS_TAG_CENTS: return sign + rows_digits(rows_magnitude(item->value) / ROWS_CENTS_PER_UNIT) + 3u;
    default: return 0;
    }
}

static void rows_put_cents(core_buf_t *text, uint64_t magnitude) {
    uint64_t fraction = magnitude % ROWS_CENTS_PER_UNIT;
    core_buf_put_u64(text, magnitude / ROWS_CENTS_PER_UNIT);
    core_buf_put_char(text, '.');
    core_buf_put_char(text, (char)('0' + fraction / 10u));
    core_buf_put_char(text, (char)('0' + fraction % 10u));
}

static void rows_item_put(core_buf_t *text, const rows_item *item) {
    if (item->tag == ROWS_TAG_LITERAL || item->tag == ROWS_TAG_TEXT) {
        core_buf_put(text, item->payload, item->length);
        return;
    }
    if (item->tag == ROWS_TAG_UNSIGNED) {
        core_buf_put_u64(text, item->value);
        return;
    }
    if (item->tag == ROWS_TAG_ROW) return;
    if (rows_negative(item->value)) core_buf_put_char(text, '-');
    if (item->tag == ROWS_TAG_SIGNED) {
        core_buf_put_u64(text, rows_magnitude(item->value));
        return;
    }
    rows_put_cents(text, rows_magnitude(item->value));
}

static bool rows_measure(const unsigned char *tail, uint32_t bytes, uint64_t *width) {
    uint32_t offset = 0;
    rows_item item;
    *width = 0;
    if (bytes > ROWS_TAIL_MAX || (tail == NULL && bytes > 0)) return false;
    if (bytes > 0 && tail[0] != ROWS_TAG_ROW) return false;
    while (offset < bytes) {
        if (!rows_item_read(tail, bytes, offset, &item)) return false;
        *width += rows_item_width(&item);
        offset += item.size;
    }
    return true;
}

static void rows_put_all(const unsigned char *tail, uint32_t bytes, core_buf_t *text) {
    uint32_t offset = 0;
    rows_item item;
    while (offset < bytes && rows_item_read(tail, bytes, offset, &item)) {
        rows_item_put(text, &item);
        offset += item.size;
    }
}

rows_render_rc rows_render(const unsigned char *tail, uint32_t bytes, core_buf_t *text) {
    uint64_t width = 0;
    size_t start = core_buf_len(text);
    if (!rows_measure(tail, bytes, &width)) return ROWS_MALFORMED;
    if (text == NULL || core_buf_overflow(text) || width > ROWS_TEXT_MAX) return ROWS_TOO_LONG;
    rows_put_all(tail, bytes, text);
    if (!core_buf_overflow(text)) return ROWS_RENDERED;
    core_buf_truncate(text, start);
    return ROWS_TOO_LONG;
}
