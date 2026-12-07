#ifndef SYSTEMS_VENUE_STAFF_VIEW_RECORDS_TESTS_VIEW_RECORDS_MODEL_H
#define SYSTEMS_VENUE_STAFF_VIEW_RECORDS_TESTS_VIEW_RECORDS_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/view_records/view_records.h"

enum { RM_TEXT_CAP = 200000, RM_ROW_CAP = 4096, RM_LIMIT = 23872, RM_FINDINGS = 512 };

typedef struct rm_input {
    const staff_answered_records *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const contracts_book *book;
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
    int64_t now;
} rm_input;

typedef struct rm_buf {
    char *text;
    size_t used;
    size_t cap;
} rm_buf;

typedef struct rm_model {
    char text[RM_TEXT_CAP];
    size_t used;
    bool is_error;
    rm_input input;
} rm_model;

typedef struct rm_page {
    size_t offset;
    size_t index;
    size_t shown;
    size_t not_shown;
} rm_page;

void rm_render(rm_model *model, const rm_input *input);

const rm_input *rm_in(void);
void rm_put(rm_buf *buf, const char *bytes, size_t length);
void rm_text(rm_buf *buf, const char *text);
void rm_number(rm_buf *buf, uint64_t value);
void rm_day(rm_buf *buf, int32_t day);
void rm_month(rm_buf *buf, int32_t day);
void rm_hm(rm_buf *buf, int64_t minutes);
void rm_clock(rm_buf *buf, int64_t utc);
void rm_count(rm_buf *buf, uint64_t count, const char *one, const char *many);
void rm_person(rm_buf *buf, uint32_t person);
void rm_name(rm_buf *buf, uint32_t person);
void rm_position(rm_buf *buf, uint8_t position);
size_t rm_field(const char *field, size_t capacity);
void rm_contract_line(rm_buf *buf, const staff_contract *contract);
void rm_positions_line(rm_buf *buf);
const char *rm_rule_word(uint8_t rule);

void rm_export(rm_buf *buf);
void rm_row(rm_buf *buf, rm_page *page, const char *row);
void rm_blocking(rm_buf *buf, int32_t month_day);

#endif
