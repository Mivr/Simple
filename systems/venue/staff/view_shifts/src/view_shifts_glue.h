#ifndef SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_SRC_VIEW_SHIFTS_GLUE_H
#define SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_SRC_VIEW_SHIFTS_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

typedef struct {
    const staff_answered_shifts *answered;
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
    view_shifts_scratch *scratch;
    core_str_t text;
    int64_t now_utc;
} view_shifts_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_shifts_plan;

typedef struct {
    uint32_t person;
    uint8_t reason;
    uint8_t position;
    uint8_t slot;
    uint8_t remove;
} view_shifts_refusal;

typedef struct {
    uint32_t offset;
    uint32_t person;
    int32_t from_night;
    int32_t to_night;
    uint8_t upcoming;
    uint8_t one_night;
    uint8_t mine;
    uint8_t reserved;
} view_shifts_span;

typedef struct {
    size_t offset;
    size_t total;
} view_shifts_range;

typedef bool (*view_shifts_item_fn)(const view_shifts_subject *subject, rows *builder, size_t index);

unsigned char *view_shifts_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const shifts_roster *view_shifts_read_roster(const ev_view *view);
const venue_calendar_calendar *view_shifts_read_calendar(const ev_view *view);
const venue_people_people *view_shifts_read_people(const ev_view *view);

void view_shifts_on_answered(const ev_view *view, const ev_head *head, const staff_answered_shifts *event, ev_out *out);
view_shifts_plan view_shifts_plan_for(const view_shifts_subject *subject, uint32_t tail_bytes);
int64_t view_shifts_seconds_of(int64_t time_us);
shifts_reader view_shifts_reader(const view_shifts_subject *subject);

void view_shifts_fill_bad_arguments(rows *builder, const void *subject);
void view_shifts_fill_broken(rows *builder, const void *subject);
void view_shifts_fill_refused(rows *builder, const void *subject);
void view_shifts_fill_list(rows *builder, const void *subject);
void view_shifts_fill_mine(rows *builder, const void *subject);
void view_shifts_fill_assign(rows *builder, const void *subject);
void view_shifts_fill_unassign(rows *builder, const void *subject);
void view_shifts_fill_add(rows *builder, const void *subject);
void view_shifts_fill_remove(rows *builder, const void *subject);
void view_shifts_fill_list_defaults(rows *builder, const void *subject);
void view_shifts_fill_set_defaults(rows *builder, const void *subject);
void view_shifts_fill_list_positions(rows *builder, const void *subject);
void view_shifts_fill_set_position(rows *builder, const void *subject);

void view_shifts_put_money(rows *builder, int32_t cents);
void view_shifts_put_minutes(rows *builder, int32_t minutes);
void view_shifts_put_day(rows *builder, int32_t day);
void view_shifts_put_dow(rows *builder, int32_t day);
void view_shifts_put_hm(rows *builder, int64_t utc);
void view_shifts_put_span(rows *builder, int64_t start_utc, int64_t end_utc);
void view_shifts_put_uuid(rows *builder, const uint8_t identity[STAFF_ID_BYTES]);
void view_shifts_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void view_shifts_put_field(rows *builder, uint8_t key, const char *field, size_t capacity);
void view_shifts_put_who(rows *builder, const view_shifts_subject *subject, uint32_t person);
void view_shifts_put_pos(rows *builder, const view_shifts_subject *subject, uint8_t position);
void view_shifts_put_key(rows *builder, const view_shifts_subject *subject, uint8_t position, uint8_t slot);
void view_shifts_put_ename(rows *builder, const shifts_event *event);
void view_shifts_put_sname(rows *builder, const view_shifts_subject *subject, const uint8_t series[STAFF_ID_BYTES]);
void view_shifts_put_series(rows *builder, const view_shifts_subject *subject, const uint8_t series[STAFF_ID_BYTES]);
void view_shifts_put_night(rows *builder, const shifts_event *event);
void view_shifts_put_reason(rows *builder, const view_shifts_subject *subject, const view_shifts_refusal *refusal);
void view_shifts_put_note_line(rows *builder, const view_shifts_subject *subject);
bool view_shifts_zero_id(const uint8_t identity[STAFF_ID_BYTES]);

void view_shifts_put_block(rows *builder, const view_shifts_subject *subject, const shifts_event *event);
void view_shifts_put_person_line(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item);
void view_shifts_put_defaults(rows *builder, const view_shifts_subject *subject, const shifts_series *defaults);
void view_shifts_put_position(rows *builder, const shifts_position *position);
void view_shifts_put_warning(rows *builder, const view_shifts_subject *subject);
size_t view_shifts_view_of(const view_shifts_subject *subject, const shifts_event *event);
size_t view_shifts_items(const view_shifts_subject *subject, rows *builder, const view_shifts_range *range,
                         view_shifts_item_fn item);
void view_shifts_put_more(rows *builder, size_t left, const char *what, size_t next_offset);
bool view_shifts_fits(const rows *builder);
shifts_event view_shifts_event_named(const view_shifts_subject *subject, const uint8_t identity[STAFF_ID_BYTES]);

void view_shifts_put_person_list(rows *builder, const view_shifts_subject *subject, const view_shifts_span *span);
void view_shifts_put_overlaps(rows *builder, const view_shifts_subject *subject, const shifts_event *event,
                              shifts_place place);
void view_shifts_put_followers(rows *builder, const view_shifts_subject *subject);

#endif
