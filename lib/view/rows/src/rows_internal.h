#ifndef LIB_VIEW_ROWS_SRC_ROWS_INTERNAL_H
#define LIB_VIEW_ROWS_SRC_ROWS_INTERNAL_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"

enum {
    ROWS_ROW_BYTES = 3,
    ROWS_LITERAL_HEAD_BYTES = 3,
    ROWS_TEXT_HEAD_BYTES = 4,
    ROWS_MASKED_HEAD_BYTES = 5,
    ROWS_NUMBER_BYTES = 10,
    ROWS_VALUE_BYTES = 8,
    ROWS_LENGTH_BYTES = 2,
    ROWS_LENGTH_MAX = 65535,
    ROWS_CENTS_PER_UNIT = 100,
    ROWS_FLAT_HEAD_BYTES = 6,
    ROWS_SHOWN_MAX = ROWS_TEXT_MAX - 1,
    ROWS_FIRST_PRINTABLE = 0x20,
    ROWS_DELETE_BYTE = 0x7F,
    ROWS_NUMBER_TEXT_BYTES = 24
};

typedef enum rows_copy {
    ROWS_COPY_PLAIN = 0, ROWS_COPY_SPACED, ROWS_COPY_BLANK, ROWS_COPY_NUMBER,
    ROWS_COPY_MASK_SPACE, ROWS_COPY_MASK_QUESTION
} rows_copy;

typedef struct rows_cell {
    unsigned char head[ROWS_NUMBER_BYTES];
    uint32_t head_bytes;
    rows_copy copy;
    core_str_t shown;
} rows_cell;

uint32_t rows_number_text(uint8_t tag, uint64_t raw, char shown[ROWS_NUMBER_TEXT_BYTES]);
unsigned char rows_spaced_byte(unsigned char byte);
unsigned char rows_mask_byte(uint8_t rule, unsigned char byte);
bool rows_mask_known(uint8_t rule);
void rows_store_le(unsigned char *place, uint64_t value, uint32_t width);
void rows_put(rows *builder, const rows_cell *cell);

#endif
