#include <stddef.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

static void rows_store_le(unsigned char *place, uint64_t value, uint32_t width) {
    for (uint32_t position = 0; position < width; position++) {
        place[position] = (unsigned char)(value >> (8u * position));
    }
}

static bool rows_claim(rows *builder, uint64_t size, uint32_t *offset) {
    if (builder->overflow) return false;
    if ((uint64_t)builder->used + size > builder->capacity || (!builder->counting && builder->bytes == NULL)) {
        builder->overflow = true;
        return false;
    }
    *offset = builder->used;
    builder->used = (uint32_t)(builder->used + size);
    return true;
}

static void rows_write(rows *builder, const unsigned char *head, uint32_t head_bytes, core_str_t payload) {
    uint32_t offset = 0;
    if (payload.len > ROWS_LENGTH_MAX || (payload.ptr == NULL && payload.len > 0)) {
        builder->overflow = true;
        return;
    }
    if (!rows_claim(builder, head_bytes + (uint64_t)payload.len, &offset) || builder->counting) return;
    memcpy(builder->bytes + offset, head, head_bytes);
    if (payload.len > 0) memcpy(builder->bytes + offset + head_bytes, payload.ptr, payload.len);
}

static void rows_open(rows *builder) {
    if (builder->rows == 0) rows_begin(builder, 0);
}

static size_t rows_literal_length(const char *literal) {
    size_t length = 0;
    if (literal == NULL) return 0;
    while (length <= ROWS_LENGTH_MAX && literal[length] != '\0') length++;
    return length;
}

static void rows_number(rows *builder, uint8_t tag, uint8_t key, uint64_t value) {
    unsigned char head[ROWS_NUMBER_BYTES] = {tag, key};
    if (builder == NULL) return;
    rows_open(builder);
    rows_store_le(head + 2, value, ROWS_VALUE_BYTES);
    rows_write(builder, head, ROWS_NUMBER_BYTES, (core_str_t){NULL, 0});
}

void rows_begin(rows *builder, uint16_t shape) {
    unsigned char head[ROWS_ROW_BYTES] = {ROWS_TAG_ROW};
    if (builder == NULL) return;
    if (builder->rows == UINT16_MAX) builder->overflow = true;
    rows_store_le(head + 1, shape, ROWS_LENGTH_BYTES);
    rows_write(builder, head, ROWS_ROW_BYTES, (core_str_t){NULL, 0});
    if (!builder->overflow) builder->rows++;
}

void rows_literal(rows *builder, const char *literal) {
    unsigned char head[ROWS_LITERAL_HEAD_BYTES] = {ROWS_TAG_LITERAL};
    core_str_t payload = {literal, rows_literal_length(literal)};
    if (builder == NULL) return;
    rows_open(builder);
    rows_store_le(head + 1, payload.len, ROWS_LENGTH_BYTES);
    rows_write(builder, head, ROWS_LITERAL_HEAD_BYTES, payload);
}

void rows_text(rows *builder, uint8_t key, core_str_t text) {
    unsigned char head[ROWS_TEXT_HEAD_BYTES] = {ROWS_TAG_TEXT, key};
    if (builder == NULL) return;
    rows_open(builder);
    rows_store_le(head + 2, text.len, ROWS_LENGTH_BYTES);
    rows_write(builder, head, ROWS_TEXT_HEAD_BYTES, text);
}

void rows_unsigned(rows *builder, uint8_t key, uint64_t value) {
    rows_number(builder, ROWS_TAG_UNSIGNED, key, value);
}

void rows_signed(rows *builder, uint8_t key, int64_t value) {
    rows_number(builder, ROWS_TAG_SIGNED, key, (uint64_t)value);
}

void rows_cents(rows *builder, uint8_t key, int64_t cents) {
    rows_number(builder, ROWS_TAG_CENTS, key, (uint64_t)cents);
}
