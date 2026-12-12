#ifndef SYSTEMS_VENUE_STAFF_SHIFTS_SRC_SHIFTS_GLUE_H
#define SYSTEMS_VENUE_STAFF_SHIFTS_SRC_SHIFTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    SHIFTS_SLOT_EVENT_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + SHIFTS_BIND_EVENT_SET,
    SHIFTS_SLOT_EVENT_SERIES_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + SHIFTS_BIND_EVENT_SERIES_SET
};

enum { SHIFTS_SLOT_MAX = 255, SHIFTS_MICROSECONDS = 1000000, SHIFTS_SCAN_PAGE = 48, SHIFTS_SCAN_SHORTEST_S = 86400 };

typedef struct shifts_problem {
    uint8_t reason;
    uint8_t position;
    uint8_t slot;
    uint32_t person;
    uint32_t holder;
} shifts_problem;

typedef struct shifts_request {
    const call_request *call;
    const uint8_t *subject;
    uint8_t command;
    uint8_t hint;
    uint8_t reserved[6];
} shifts_request;

typedef bool (*shifts_visit_fn)(void *context, const venue_calendar_entry *entry);

const shifts_roster *shifts_read_roster(const ev_view *view);
const venue_calendar_calendar *shifts_read_calendar(const ev_view *view);

bool shifts_emit_position_set(ev_out *out, const staff_position *event);
unsigned char *shifts_emit_defaults_set(ev_out *out, const staff_defaults *event, uint32_t tail_bytes);
bool shifts_emit_rejected(ev_out *out, const staff_shift_refusal *event);
unsigned char *shifts_emit_answered(ev_out *out, const staff_answered_shifts *event, uint32_t tail_bytes);
bool shifts_emit_event_frozen(ev_out *out, const staff_frozen *event);

void shifts_on_put_position(const ev_view *view, const ev_head *head, const staff_put_position *event, ev_out *out);
void shifts_on_put_defaults(const ev_view *view, const ev_head *head, const staff_put_defaults *event, ev_out *out);
void shifts_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void shifts_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void shifts_on_event_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out);
void shifts_on_event_series_set(const ev_view *view, const ev_head *head, const calendar_put_event_series *event,
                                ev_out *out);
void shifts_on_answered(const ev_view *view, const ev_head *head, const staff_answered_shifts *event, ev_out *out);

void shifts_roster_on_position_set(shifts_roster *state, const ev_head *head, const staff_position *event);
void shifts_roster_on_defaults_set(shifts_roster *state, const ev_head *head, const staff_defaults *event,
                                   ev_bytes tail);
void shifts_roster_on_row_set(shifts_roster *state, const ev_head *head, const staff_shift_row *event);
void shifts_roster_on_row_dropped(shifts_roster *state, const ev_head *head, const staff_row_drop *event);
void shifts_roster_on_note_set(shifts_roster *state, const ev_head *head, const staff_note *event, ev_bytes tail);
void shifts_roster_on_event_frozen(shifts_roster *state, const ev_head *head, const staff_frozen *event);
void shifts_roster_on_rejected(shifts_roster *state, const ev_head *head, const staff_shift_refusal *event);
void shifts_roster_on_started(shifts_roster *state, const ev_head *head, const ev_started *event);
void shifts_roster_on_clock_tick(shifts_roster *state, const ev_head *head, const clock_tick *event);
void shifts_roster_on_clock_wake(shifts_roster *state, const ev_head *head, const clock_wake *event);

uint32_t shifts_free_entries(const shifts_roster *roster);
venue_calendar_span shifts_freeze_span(int64_t now);
bool shifts_freezable(const shifts_reader *reader, const venue_calendar_entry *known, uint32_t free_entries,
                      staff_frozen *fact);
clockwake_need shifts_next_start(const venue_calendar_calendar *calendar, int64_t now);
void shifts_post_step(const ev_view *view, const ev_head *head, ev_out *out);

bool shifts_call_holds(const call_request *call);
bool shifts_bytes_zero(const void *bytes, size_t count);
bool shifts_same_id(const uint8_t *left, const uint8_t *right);
bool shifts_reader_ok(const shifts_reader *reader);
bool shifts_known_event(const venue_calendar_entry *entry);
size_t shifts_text_length(const char *text, size_t cap);
bool shifts_name_ok(const char *name, size_t cap);
bool shifts_same_name(core_str_t left, core_str_t right);
bool shifts_offset_ok(int16_t offset);
bool shifts_pay_ok(int32_t pay_cents);
int64_t shifts_seconds_of(int64_t time_us);
int64_t shifts_clamped_add(int64_t base, int64_t delta);

uint32_t shifts_entry_at(const shifts_roster *roster, const uint8_t identity[STAFF_ID_BYTES]);
const shifts_entry *shifts_entry_of(const shifts_roster *roster, const uint8_t identity[STAFF_ID_BYTES]);
uint32_t shifts_free_entry(const shifts_roster *roster);
uint32_t shifts_free_note(const shifts_roster *roster);
uint32_t shifts_free_series(const shifts_roster *roster);
uint32_t shifts_series_at(const shifts_roster *roster, const uint8_t series[STAFF_ID_BYTES]);
uint32_t shifts_note_at(const shifts_roster *roster, const uint8_t event[STAFF_ID_BYTES], shifts_place place);
int32_t shifts_position_pay(const shifts_roster *roster, uint8_t number);
const shifts_series *shifts_applying(const shifts_roster *roster, const uint8_t series[STAFF_ID_BYTES],
                                     int64_t start_utc);
const shifts_line *shifts_find_head(const shifts_series *defaults, shifts_place place);
bool shifts_head_at(const shifts_series *defaults, uint8_t head, shifts_item *out);

bool shifts_classify(const shifts_scope *scope, const shifts_row *row, shifts_item *out);
void shifts_walk_start(shifts_walk *walk, const shifts_scope *scope);
bool shifts_walk_next(shifts_walk *walk, shifts_item *out);
void shifts_scope_of(const shifts_roster *roster, const shifts_event *event, shifts_scope *out);
void shifts_shift_of(const shifts_scope *scope, const shifts_item *item, shifts_shift *out);
void shifts_scan(const venue_calendar_calendar *calendar, const venue_calendar_span *span, shifts_visit_fn visit,
                 void *context);

void shifts_count_up(uint32_t *counter);
void shifts_count_down(uint32_t *counter);
void shifts_drop_note(shifts_roster *state, const uint8_t event[STAFF_ID_BYTES], shifts_place place);
void shifts_drop_stale_notes(shifts_roster *state, uint32_t index);
void shifts_freeze_entry(shifts_roster *state, uint32_t index, const staff_frozen *frozen);
uint32_t shifts_claim_entry(shifts_roster *state, const uint8_t identity[STAFF_ID_BYTES]);

bool shifts_refuse(ev_out *out, const shifts_request *request, const shifts_problem *problem);
bool shifts_answer(ev_out *out, const shifts_request *request, uint8_t outcome, const shifts_problem *problem);

#endif
