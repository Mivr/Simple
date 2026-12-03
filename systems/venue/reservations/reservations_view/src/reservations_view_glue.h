#ifndef SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_VIEW_SRC_RESERVATIONS_VIEW_GLUE_H
#define SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_VIEW_SRC_RESERVATIONS_VIEW_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/reservations/reservations_view/reservations_view.h"
#include "systems/venue/shared/venue_people/venue_people.h"

typedef struct {
    const reservations_answered *answered;
    const resv_book *book;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
    reservations_view_scratch *scratch;
    core_str_t text;
} reservations_view_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} reservations_view_plan;

typedef struct {
    const reservations_view_subject *subject;
    rows *builder;
    uint64_t offset;
    uint64_t position;
    uint64_t resume;
    bool with_cancelled;
    bool stopped;
} reservations_view_walk;

unsigned char *reservations_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const resv_book *reservations_view_read_book(const ev_view *view);
const venue_calendar_calendar *reservations_view_read_calendar(const ev_view *view);
const venue_people_people *reservations_view_read_people(const ev_view *view);

void reservations_view_on_answered(const ev_view *view, const ev_head *head, const reservations_answered *event, ev_out *out);
reservations_view_plan reservations_view_plan_for(const reservations_view_subject *subject, uint32_t tail_bytes);

void reservations_view_put_value(rows *builder, uint8_t key, core_str_t text);
void reservations_view_put_padded(rows *builder, uint8_t key, const char *bytes, size_t capacity);
void reservations_view_put_uuid(rows *builder, uint8_t key, const uint8_t identity[16]);
void reservations_view_put_time(rows *builder, uint8_t key, int64_t utc);
void reservations_view_put_day(rows *builder, uint8_t key, int32_t day);
void reservations_view_put_arrival(rows *builder, uint16_t minutes);
void reservations_view_put_fields(rows *builder, uint8_t fields);
void reservations_view_put_count(rows *builder, uint64_t count, const char *one, const char *many);
const char *reservations_view_status_word(uint8_t status);
const char *reservations_view_mark_word(uint8_t mark);
core_str_t reservations_view_padded(const char *bytes, size_t capacity);

void reservations_view_put_event(rows *builder, const reservations_view_subject *subject, const uint8_t event[16]);
bool reservations_view_put_block(rows *builder, const reservations_view_subject *subject, const uint8_t identity[16]);
void reservations_view_put_history(rows *builder, const reservations_view_subject *subject, const uint8_t identity[16]);
void reservations_view_put_person(rows *builder, const venue_people_people *people, uint32_t person);

void reservations_view_fill_list(rows *builder, const void *subject);
void reservations_view_fill_offset(rows *builder, const void *subject);
void reservations_view_fill_get(rows *builder, const void *subject);
void reservations_view_fill_requested(rows *builder, const void *subject);
void reservations_view_fill_refused(rows *builder, const void *subject);
void reservations_view_fill_bad_arguments(rows *builder, const void *subject);
void reservations_view_fill_broken(rows *builder, const void *subject);

void reservations_view_walk_event(reservations_view_walk *walk, const uint8_t event[16]);
void reservations_view_put_closing(const reservations_view_walk *walk, uint64_t total);
bool reservations_view_offset_fits(const reservations_view_subject *subject);
uint64_t reservations_view_list_total(const reservations_view_subject *subject);
uint64_t reservations_view_event_total(const reservations_view_subject *subject, const uint8_t event[16], bool with_cancelled);

#endif
