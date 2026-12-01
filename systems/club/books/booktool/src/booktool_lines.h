#ifndef BOOKTOOL_SRC_LINES_H
#define BOOKTOOL_SRC_LINES_H

#include "systems/club/books/booktool/src/booktool_internal.h"

typedef enum { BOOKTOOL_LINE_RECORDED, BOOKTOOL_LINE_HELD, BOOKTOOL_LINE_REFUSED } booktool_line_outcome_t;

typedef struct {
    core_str_t name;
    core_str_t reference;
    char party_account[BANKBOOK_PARTY_ACCOUNT_MAX];
} booktool_line_texts_t;

typedef struct {
    size_t index;
    char field[BOOKTOOL_FIELD_NAME_BYTES];
    bool has_value_date;
    bool has_night;
    int32_t value_day;
    int32_t night;
} booktool_line_reading_t;

typedef struct {
    uint8_t outcome;
    uint8_t reason;
    uint8_t stopped_field;
    uint8_t stopped_reason;
} booktool_line_mark_t;

typedef struct {
    uint16_t statement;
    size_t n_lines;
} booktool_batch_t;

_Static_assert(sizeof(booktool_line_mark_t) == sizeof(uint32_t), "a line's mark is kept in one word of the context");
_Static_assert(BOOKTOOL_PAGE_LINES >= BOOKTOOL_SUBMIT_LINES_MAX, "every submitted line has a word for its mark");

bool booktool_read_line(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                        booktool_line_texts_t *texts, core_buf_t *text);
bool booktool_line_texts(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                         booktool_line_texts_t *texts, core_buf_t *text);
const char *booktool_field(booktool_line_reading_t *reading, const char *field);
booktool_line_mark_t booktool_mark(const booktool_ctx_t *ctx, size_t position);
bool booktool_put_batch(core_buf_t *text, const booktool_run_t *run, const booktool_batch_t *batch);
#endif
