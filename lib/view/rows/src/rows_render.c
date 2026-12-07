#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

typedef struct rows_item {
    uint8_t tag;
    uint32_t size;
    uint32_t length;
    const unsigned char *payload;
    uint64_t value;
    uint8_t rule;
} rows_item;

static uint64_t rows_load_le(const unsigned char *place, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t position = width; position > 0; position--) value = (value << 8u) | place[position - 1];
    return value;
}

static bool rows_item_payload(const unsigned char *place, uint32_t left, uint32_t head_bytes, rows_item *item) {
    if (left < head_bytes) return false;
    item->length = (uint32_t)rows_load_le(place + head_bytes - ROWS_LENGTH_BYTES, ROWS_LENGTH_BYTES);
    item->payload = place + head_bytes;
    item->size = head_bytes + item->length;
    return (uint64_t)item->size <= left;
}

static bool rows_item_masked(const unsigned char *place, uint32_t left, rows_item *item) {
    if (!rows_item_payload(place, left, ROWS_MASKED_HEAD_BYTES, item)) return false;
    item->rule = place[2];
    return rows_mask_known(item->rule);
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
    case ROWS_TAG_TEXT:
    case ROWS_TAG_SPACED: return rows_item_payload(place, left, ROWS_TEXT_HEAD_BYTES, item);
    case ROWS_TAG_MASKED: return rows_item_masked(place, left, item);
    case ROWS_TAG_UNSIGNED:
    case ROWS_TAG_SIGNED:
    case ROWS_TAG_CENTS: return rows_item_number(place, left, item);
    default: return false;
    }
}

static uint64_t rows_item_width(const rows_item *item) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    switch (item->tag) {
    case ROWS_TAG_ROW: return 0;
    case ROWS_TAG_LITERAL:
    case ROWS_TAG_TEXT:
    case ROWS_TAG_SPACED:
    case ROWS_TAG_MASKED: return item->length;
    default: return rows_number_text(item->tag, item->value, digits);
    }
}

static void rows_put_spaced(core_buf_t *text, const rows_item *item) {
    for (uint32_t position = 0; position < item->length; position++) {
        unsigned char shown = rows_spaced_byte(item->payload[position]);
        core_buf_put(text, &shown, 1);
    }
}

static void rows_put_masked(core_buf_t *text, const rows_item *item) {
    for (uint32_t position = 0; position < item->length; position++) {
        unsigned char shown = rows_mask_byte(item->rule, item->payload[position]);
        core_buf_put(text, &shown, 1);
    }
}

static void rows_item_put(core_buf_t *text, const rows_item *item) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    switch (item->tag) {
    case ROWS_TAG_ROW: return;
    case ROWS_TAG_LITERAL:
    case ROWS_TAG_TEXT: core_buf_put(text, item->payload, item->length); return;
    case ROWS_TAG_SPACED: rows_put_spaced(text, item); return;
    case ROWS_TAG_MASKED: rows_put_masked(text, item); return;
    default: core_buf_put(text, digits, rows_number_text(item->tag, item->value, digits)); return;
    }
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
