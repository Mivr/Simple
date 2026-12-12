#ifndef SYSTEMS_OUTSIDE_D1_D1_PARSE_SRC_D1_PARSE_GLUE_H
#define SYSTEMS_OUTSIDE_D1_D1_PARSE_SRC_D1_PARSE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"
#include "systems/outside/foreign/outside_foreign.h"

const d1_parse_walk *d1_parse_read_walk(const ev_view *view);
const d1_parse_brands *d1_parse_read_brands(const ev_view *view);

bool d1_parse_emit_calendar_put_event(ev_out *out, const calendar_put_event *event);
unsigned char *d1_parse_emit_calendar_put_name(ev_out *out, const calendar_put_name *event, uint32_t tail_bytes);
unsigned char *d1_parse_emit_calendar_put_slug(ev_out *out, const calendar_put_name *event, uint32_t tail_bytes);
unsigned char *d1_parse_emit_calendar_put_brand(ev_out *out, const calendar_put_brand *event, uint32_t tail_bytes);
bool d1_parse_emit_calendar_put_event_series(ev_out *out, const calendar_put_event_series *event);
unsigned char *d1_parse_emit_calendar_put_series(ev_out *out, const calendar_put_series *event, uint32_t tail_bytes);
bool d1_parse_emit_calendar_drop_event_gap(ev_out *out, const calendar_drop_event_gap *event);
bool d1_parse_emit_calendar_drop_series_gap(ev_out *out, const calendar_drop_event_gap *event);
unsigned char *d1_parse_emit_reservations_put(ev_out *out, const reservations_core *event, uint32_t tail_bytes);
bool d1_parse_emit_reservations_put_cancelled(ev_out *out, const reservations_cancelled *event);
bool d1_parse_emit_reservations_drop(ev_out *out, const reservations_removal *event);
bool d1_parse_emit_result(ev_out *out, const outcall_result *event);
bool d1_parse_emit_parse_next(ev_out *out, const d1_parse_next *event);
bool d1_parse_emit_pull_again(ev_out *out, const d1_pull_again *event);
bool d1_parse_emit_parse_slice(ev_out *out, const d1_parse_slice *event);

typedef struct d1_parse_room {
    d1_parse_walker walker;
    d1_parse_walk after;
    ev_head head;
    bool begun;
    bool sliced;
    uint8_t reserved[6];
} d1_parse_room;

_Static_assert(sizeof(d1_parse_room) <= D1_PARSE_SCRATCH_BYTES, "the walker and a copy of the walk fit the scratch");

d1_parse_room *d1_parse_room_of(ev_out *out);
void d1_parse_after_slice(ev_out *out, const d1_parse_slice *event);
void d1_parse_after_pull_again(ev_out *out, const d1_pull_again *event);
void d1_parse_after_result(ev_out *out, const outcall_result *event);
void d1_parse_after_next(ev_out *out, const d1_parse_next *event);

void d1_parse_answered_decide(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void d1_parse_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void d1_parse_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void d1_parse_slice_decide(const ev_view *view, const ev_head *head, const d1_parse_slice *event, ev_out *out);

void d1_parse_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void d1_parse_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void d1_parse_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void d1_parse_on_parse_slice(const ev_view *view, const ev_head *head, const d1_parse_slice *event, ev_out *out);

void d1_parse_walk_on_go(d1_parse_walk *state, const ev_head *head, const outcall_go *event);
void d1_parse_walk_on_answered(d1_parse_walk *state, const ev_head *head, const outcall_answered *event);
void d1_parse_walk_on_done(d1_parse_walk *state, const ev_head *head, const outcall_done *event);
void d1_parse_walk_on_parse_next(d1_parse_walk *state, const ev_head *head, const d1_parse_next *event);
void d1_parse_walk_on_result(d1_parse_walk *state, const ev_head *head, const outcall_result *event);
void d1_parse_walk_on_pull_again(d1_parse_walk *state, const ev_head *head, const d1_pull_again *event);
void d1_parse_walk_on_started(d1_parse_walk *state, const ev_head *head, const ev_started *event);
void d1_parse_walk_on_parse_slice(d1_parse_walk *state, const ev_head *head, const d1_parse_slice *event);
void d1_parse_walk_on_clock_tick(d1_parse_walk *state, const ev_head *head, const clock_tick *event);
void d1_parse_walk_on_clock_wake(d1_parse_walk *state, const ev_head *head, const clock_wake *event);
void d1_parse_brands_on_brands_set(d1_parse_brands *state, const ev_head *head, const d1_brands_set *event, ev_bytes tail);

#endif
