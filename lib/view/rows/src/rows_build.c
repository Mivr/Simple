#include <stddef.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

void rows_store_le(unsigned char *place, uint64_t value, uint32_t width) {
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

static bool rows_cell_valid(const rows_cell *cell) {
    if (cell->shown.len > ROWS_LENGTH_MAX) return false;
    return cell->shown.ptr != NULL || cell->shown.len == 0 || cell->copy == ROWS_COPY_BLANK;
}

static uint64_t rows_column_after(uint32_t column, const rows_cell *cell) {
    size_t position = cell->shown.len;
    if (cell->copy == ROWS_COPY_PLAIN) {
        while (position > 0 && cell->shown.ptr[position - 1] != '\n') position--;
    }
    if (cell->copy != ROWS_COPY_PLAIN || position == 0) return (uint64_t)column + cell->shown.len;
    return cell->shown.len - position;
}

static bool rows_track(rows *builder, const rows_cell *cell) {
    uint64_t shown = (uint64_t)builder->shown + cell->shown.len;
    uint64_t column = rows_column_after(builder->column, cell);
    if (shown > UINT32_MAX || column > UINT32_MAX) {
        builder->overflow = true;
        return false;
    }
    builder->shown = (uint32_t)shown;
    builder->column = (uint32_t)column;
    return true;
}

static unsigned char rows_copied_byte(rows_copy copy, unsigned char byte) {
    switch (copy) {
    case ROWS_COPY_SPACED: return rows_spaced_byte(byte);
    case ROWS_COPY_MASK_SPACE: return rows_mask_byte(ROWS_MASK_SPACE, byte);
    case ROWS_COPY_MASK_QUESTION: return rows_mask_byte(ROWS_MASK_QUESTION, byte);
    default: return byte;
    }
}

static bool rows_copy_changes(rows_copy copy) {
    return copy == ROWS_COPY_SPACED || copy == ROWS_COPY_MASK_SPACE || copy == ROWS_COPY_MASK_QUESTION;
}

static void rows_copy_into(unsigned char *place, core_str_t bytes, rows_copy copy) {
    if (copy == ROWS_COPY_BLANK) {
        memset(place, ' ', bytes.len);
        return;
    }
    if (!rows_copy_changes(copy)) {
        if (bytes.len > 0) memcpy(place, bytes.ptr, bytes.len);
        return;
    }
    for (size_t position = 0; position < bytes.len; position++) {
        place[position] = rows_copied_byte(copy, (unsigned char)bytes.ptr[position]);
    }
}

static core_str_t rows_payload(const rows_cell *cell) {
    return cell->copy == ROWS_COPY_NUMBER ? (core_str_t){NULL, 0} : cell->shown;
}

void rows_put(rows *builder, const rows_cell *cell) {
    uint32_t offset = 0;
    core_str_t payload = rows_payload(cell);
    uint64_t size = builder->flat ? cell->shown.len : (uint64_t)cell->head_bytes + payload.len;
    if (!rows_cell_valid(cell)) {
        builder->overflow = true;
        return;
    }
    if (!rows_track(builder, cell) || !rows_claim(builder, size, &offset) || builder->counting) return;
    if (builder->flat) {
        rows_copy_into(builder->bytes + offset, cell->shown, cell->copy);
        return;
    }
    memcpy(builder->bytes + offset, cell->head, cell->head_bytes);
    rows_copy_into(builder->bytes + offset + cell->head_bytes, payload,
                   cell->copy == ROWS_COPY_BLANK ? ROWS_COPY_BLANK : ROWS_COPY_PLAIN);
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

static void rows_keyed(rows *builder, uint8_t tag, uint8_t key, core_str_t text) {
    rows_cell cell = {.head = {tag, key}, .head_bytes = ROWS_TEXT_HEAD_BYTES, .shown = text};
    if (builder == NULL) return;
    cell.copy = tag == ROWS_TAG_SPACED ? ROWS_COPY_SPACED : ROWS_COPY_PLAIN;
    rows_open(builder);
    rows_store_le(cell.head + 2, text.len, ROWS_LENGTH_BYTES);
    rows_put(builder, &cell);
}

static void rows_number(rows *builder, uint8_t tag, uint8_t key, uint64_t value) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    rows_cell cell = {.head = {tag, key}, .head_bytes = ROWS_NUMBER_BYTES, .copy = ROWS_COPY_NUMBER};
    if (builder == NULL) return;
    cell.shown = (core_str_t){digits, rows_number_text(tag, value, digits)};
    rows_open(builder);
    rows_store_le(cell.head + 2, value, ROWS_VALUE_BYTES);
    rows_put(builder, &cell);
}

void rows_begin(rows *builder, uint16_t shape) {
    rows_cell cell = {.head = {ROWS_TAG_ROW}, .head_bytes = ROWS_ROW_BYTES, .copy = ROWS_COPY_NUMBER};
    if (builder == NULL || builder->flat) return;
    if (builder->rows == UINT16_MAX) builder->overflow = true;
    rows_store_le(cell.head + 1, shape, ROWS_LENGTH_BYTES);
    rows_put(builder, &cell);
    if (!builder->overflow) builder->rows++;
}

void rows_literal(rows *builder, const char *literal) {
    rows_cell cell = {.head = {ROWS_TAG_LITERAL}, .head_bytes = ROWS_LITERAL_HEAD_BYTES, .copy = ROWS_COPY_PLAIN};
    if (builder == NULL) return;
    cell.shown = (core_str_t){literal, rows_literal_length(literal)};
    rows_open(builder);
    rows_store_le(cell.head + 1, cell.shown.len, ROWS_LENGTH_BYTES);
    rows_put(builder, &cell);
}

void rows_pad_to(rows *builder, uint32_t column) {
    rows_cell cell = {.head = {ROWS_TAG_LITERAL}, .head_bytes = ROWS_LITERAL_HEAD_BYTES, .copy = ROWS_COPY_BLANK};
    if (builder == NULL || builder->column >= column) return;
    cell.shown = (core_str_t){NULL, column - builder->column};
    rows_open(builder);
    rows_store_le(cell.head + 1, cell.shown.len, ROWS_LENGTH_BYTES);
    rows_put(builder, &cell);
}

void rows_text(rows *builder, uint8_t key, core_str_t text) {
    rows_keyed(builder, ROWS_TAG_TEXT, key, text);
}

void rows_text_spaced(rows *builder, uint8_t key, core_str_t text) {
    rows_keyed(builder, ROWS_TAG_SPACED, key, text);
}

void rows_text_masked(rows *builder, uint8_t key, core_str_t text, uint8_t rule) {
    rows_cell cell = {.head = {ROWS_TAG_MASKED, key, rule}, .head_bytes = ROWS_MASKED_HEAD_BYTES, .shown = text};
    if (builder == NULL) return;
    if (!rows_mask_known(rule)) {
        builder->overflow = true;
        return;
    }
    cell.copy = rule == ROWS_MASK_SPACE ? ROWS_COPY_MASK_SPACE : ROWS_COPY_MASK_QUESTION;
    rows_open(builder);
    rows_store_le(cell.head + 3, text.len, ROWS_LENGTH_BYTES);
    rows_put(builder, &cell);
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
