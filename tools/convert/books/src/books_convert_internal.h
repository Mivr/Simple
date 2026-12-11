#ifndef TOOLS_CONVERT_BOOKS_SRC_BOOKS_CONVERT_INTERNAL_H
#define TOOLS_CONVERT_BOOKS_SRC_BOOKS_CONVERT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/convert/books/books_convert.h"
#include "tools/convert/books/old/old_books.h"
#include "tools/convert/books/old/old_invoices.h"

enum {
    BOOKS_CONVERT_OLD_VERSION = 1,
    BOOKS_CONVERT_CODE = 0xFF,
    BOOKS_CONVERT_CODES_AT = 36,
    BOOKS_CONVERT_FIELDS_AT = 34,
    BOOKS_CONVERT_FAMILY_MASK = 0xFFF0,
    BOOKS_CONVERT_ROWS = 25,
    BOOKS_CONVERT_EIK_STAGE = 4,
    BOOKS_CONVERT_BIC_STAGE = 5,
    BOOKS_CONVERT_IBAN_STAGE = 6
};

typedef struct books_convert_command {
    uint16_t old_command;
    uint16_t request;
} books_convert_command;

typedef struct books_convert_row books_convert_row;

typedef convert_rc (*books_convert_write_fn)(books_convert *books, const books_convert_row *row, const unsigned char *old,
                                             convert *frame);

struct books_convert_row {
    uint16_t old_type;
    uint16_t old_bytes;
    uint16_t new_kind;
    uint8_t held;
    uint8_t command_at;
    const books_convert_command *commands;
    uint8_t command_count;
    bool text;
    books_convert_write_fn write;
};

typedef struct books_convert_text {
    uint8_t field;
    uint8_t length_at;
    uint8_t capacity;
    uint8_t missing;
} books_convert_text;

typedef struct books_convert_out {
    uint16_t kind;
    uint32_t bytes;
    convert_time time;
    int64_t when;
    uint32_t text_bytes;
    const uint16_t *lengths;
    uint32_t text_count;
} books_convert_out;

typedef struct books_convert_shape {
    uint16_t kind;
    uint32_t fixed;
    uint32_t tail_rows;
    convert_time time;
    int64_t when;
    const void *event;
} books_convert_shape;

typedef struct books_convert_texts {
    uint16_t length[BOOKS_CONVERT_STAGES];
    uint8_t missing;
    uint32_t total;
    const char *pending;
} books_convert_texts;

const books_convert_row *books_convert_row_of(uint16_t type);
const books_convert_row *books_convert_rows(uint32_t *count);

bool books_convert_zero(const unsigned char *bytes, uint32_t count);
convert_rc books_convert_stop(convert *frame, uint16_t kind, const char *field, uint64_t value);
convert_rc books_convert_emit(books_convert *books, convert *frame, const books_convert_out *out);
convert_rc books_convert_finish(books_convert *books, convert *frame, const books_convert_shape *shape, const books_convert_texts *texts);
convert_rc books_convert_rules(books_convert *books, convert *frame, uint16_t kind, uint32_t bytes);

bool books_convert_part_of(const convert_old *record, textparts_part_t *part, uint32_t *owner);
void books_convert_stage_open(books_convert_stage *stage, uint32_t owner, uint8_t field, uint16_t capacity);
bool books_convert_stage_owns(const books_convert_stage *stage, uint32_t owner, uint8_t field);
convert_rc books_convert_stage_apply(books_convert_stage *stage, const textparts_part_t *part, convert *frame, uint16_t kind);
bool books_convert_stage_complete(const books_convert_stage *stage);
bool books_convert_code_ok(uint8_t field, const char *text, uint32_t length);
bool books_convert_stage_repeats(const books_convert_stage *stage, const textparts_part_t *part);

const books_convert_text *books_convert_texts_of(books_convert_held held, uint32_t *count);
uint16_t books_convert_declared(const books_convert_text *text, const unsigned char *old, uint16_t codes);
void books_convert_open_stages(books_convert *books, const unsigned char *old, books_convert_held held, uint16_t codes);
uint16_t books_convert_codes_of(const unsigned char *old, books_convert_held held);
void books_convert_gather(const books_convert *books, books_convert_held held, const unsigned char *old, books_convert_texts *texts);
uint32_t books_convert_append(const books_convert *books, unsigned char *cursor, const books_convert_texts *texts, uint32_t tail_rows);

bool books_convert_keeps(const books_convert *books, const convert_old *record);
convert_rc books_convert_take(books_convert *books, const convert_old *record, convert *frame);
convert_rc books_convert_begin(books_convert *books, const convert_old *record, const books_convert_row *row, convert *frame);
convert_rc books_convert_flush(books_convert *books, convert *frame);
convert_rc books_convert_lone(books_convert *books, const convert_old *record, convert *frame);

convert_rc books_convert_write_copy(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame);
convert_rc books_convert_write_rejected(books_convert *books, const books_convert_row *row, const unsigned char *old,
                                        convert *frame);
convert_rc books_convert_write_voided(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame);
convert_rc books_convert_write_month_mark(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame);
convert_rc books_convert_write_closed(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame);
convert_rc books_convert_write_reopened(books_convert *books, const books_convert_row *row, const unsigned char *old,
                                        convert *frame);
convert_rc books_convert_write_file(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame);
convert_rc books_convert_write_reading(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame);
convert_rc books_convert_write_corrected(books_convert *books, const books_convert_row *row, const unsigned char *old,
                                         convert *frame);
convert_rc books_convert_write_mark(books_convert *books, const books_convert_row *row, const unsigned char *old,
                                         convert *frame);
convert_rc books_convert_write_payment(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame);
convert_rc books_convert_write_line(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame);
convert_rc books_convert_write_member(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame);
convert_rc books_convert_write_dissolve(books_convert *books, const books_convert_row *row, const unsigned char *old,
                                        convert *frame);

#endif
