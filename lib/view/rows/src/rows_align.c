#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

static void rows_pad_for(rows *builder, uint8_t tag, uint64_t raw, uint32_t end) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    uint32_t width = rows_number_text(tag, raw, digits);
    if (end > width) rows_pad_to(builder, end - width);
}

void rows_unsigned_right(rows *builder, uint8_t key, uint64_t value, uint32_t end) {
    rows_pad_for(builder, ROWS_TAG_UNSIGNED, value, end);
    rows_unsigned(builder, key, value);
}

void rows_signed_right(rows *builder, uint8_t key, int64_t value, uint32_t end) {
    rows_pad_for(builder, ROWS_TAG_SIGNED, (uint64_t)value, end);
    rows_signed(builder, key, value);
}

void rows_cents_right(rows *builder, uint8_t key, int64_t cents, uint32_t end) {
    rows_pad_for(builder, ROWS_TAG_CENTS, (uint64_t)cents, end);
    rows_cents(builder, key, cents);
}

uint32_t rows_shown(const rows *builder) {
    return builder == NULL ? 0 : builder->shown;
}

uint32_t rows_column(const rows *builder) {
    return builder == NULL ? 0 : builder->column;
}

static void rows_restore_flat(rows *builder, const rows *mark) {
    if (mark->shown > UINT32_MAX - ROWS_FLAT_HEAD_BYTES) {
        builder->overflow = true;
        return;
    }
    builder->used = ROWS_FLAT_HEAD_BYTES + mark->shown;
}

void rows_restore(rows *builder, const rows *mark) {
    if (builder == NULL || mark == NULL) return;
    builder->shown = mark->shown;
    builder->column = mark->column;
    builder->overflow = mark->overflow;
    if (builder->flat) {
        rows_restore_flat(builder, mark);
        return;
    }
    builder->used = mark->used;
    builder->rows = mark->rows;
}
