#ifndef LIB_VIEW_ROWS_ROWS_H
#define LIB_VIEW_ROWS_ROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"

enum {
    ROWS_TAIL_MAX = 65488,
    ROWS_TEXT_MAX = 32768,
    ROWS_TAG_ROW = 1,
    ROWS_TAG_LITERAL = 2,
    ROWS_TAG_TEXT = 3,
    ROWS_TAG_UNSIGNED = 4,
    ROWS_TAG_SIGNED = 5,
    ROWS_TAG_CENTS = 6,
    ROWS_TAG_SPACED = 7,
    ROWS_TAG_MASKED = 8,
    ROWS_MASK_SPACE = 1,
    ROWS_MASK_QUESTION = 2
};

typedef enum rows_render_rc { ROWS_RENDERED = 0, ROWS_MALFORMED, ROWS_TOO_LONG } rows_render_rc;

typedef struct rows {
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t used;
    uint32_t shown;
    uint32_t column;
    uint16_t rows;
    bool counting;
    bool overflow;
    bool flat;
    uint8_t reserved[3];
} rows;

typedef void (*rows_fill_fn)(rows *builder, const void *subject);

typedef struct rows_reply {
    rows_fill_fn fill;
    const void *subject;
    uint8_t is_error;
    uint8_t reserved[7];
} rows_reply;

void rows_begin(rows *builder, uint16_t shape);
void rows_literal(rows *builder, const char *literal);
void rows_text(rows *builder, uint8_t key, core_str_t text);
void rows_unsigned(rows *builder, uint8_t key, uint64_t value);
void rows_signed(rows *builder, uint8_t key, int64_t value);
void rows_cents(rows *builder, uint8_t key, int64_t cents);

void rows_text_spaced(rows *builder, uint8_t key, core_str_t text);
void rows_text_masked(rows *builder, uint8_t key, core_str_t text, uint8_t rule);
void rows_pad_to(rows *builder, uint32_t column);
void rows_unsigned_right(rows *builder, uint8_t key, uint64_t value, uint32_t end);
void rows_signed_right(rows *builder, uint8_t key, int64_t value, uint32_t end);
void rows_cents_right(rows *builder, uint8_t key, int64_t cents, uint32_t end);
uint32_t rows_shown(const rows *builder);
uint32_t rows_column(const rows *builder);
void rows_restore(rows *builder, const rows *mark);

uint32_t rows_prepare(const rows_reply *reply, uint64_t conn, call_reply *fixed);
void rows_fill(const rows_reply *reply, unsigned char *tail, uint32_t bytes);
rows_render_rc rows_render(const unsigned char *tail, uint32_t bytes, core_buf_t *text);

#endif
