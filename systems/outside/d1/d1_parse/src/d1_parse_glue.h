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

void d1_parse_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void d1_parse_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void d1_parse_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

void d1_parse_walk_on_go(d1_parse_walk *state, const ev_head *head, const outcall_go *event);
void d1_parse_walk_on_answered(d1_parse_walk *state, const ev_head *head, const outcall_answered *event);
void d1_parse_walk_on_done(d1_parse_walk *state, const ev_head *head, const outcall_done *event);
void d1_parse_walk_on_parse_next(d1_parse_walk *state, const ev_head *head, const d1_parse_next *event);
void d1_parse_walk_on_result(d1_parse_walk *state, const ev_head *head, const outcall_result *event);
void d1_parse_walk_on_pull_again(d1_parse_walk *state, const ev_head *head, const d1_pull_again *event);
void d1_parse_walk_on_started(d1_parse_walk *state, const ev_head *head, const ev_started *event);
void d1_parse_walk_on_calendar_put_event(d1_parse_walk *state, const ev_head *head, const calendar_put_event *event);
void d1_parse_walk_on_calendar_put_name(d1_parse_walk *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void d1_parse_walk_on_calendar_put_slug(d1_parse_walk *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void d1_parse_walk_on_calendar_put_brand(d1_parse_walk *state, const ev_head *head, const calendar_put_brand *event, ev_bytes tail);
void d1_parse_walk_on_calendar_put_event_series(d1_parse_walk *state, const ev_head *head, const calendar_put_event_series *event);
void d1_parse_walk_on_calendar_put_series(d1_parse_walk *state, const ev_head *head, const calendar_put_series *event, ev_bytes tail);
void d1_parse_walk_on_calendar_drop_event_gap(d1_parse_walk *state, const ev_head *head, const calendar_drop_event_gap *event);
void d1_parse_walk_on_calendar_drop_series_gap(d1_parse_walk *state, const ev_head *head, const calendar_drop_event_gap *event);
void d1_parse_walk_on_reservations_put(d1_parse_walk *state, const ev_head *head, const reservations_core *event, ev_bytes tail);
void d1_parse_walk_on_reservations_put_cancelled(d1_parse_walk *state, const ev_head *head, const reservations_cancelled *event);
void d1_parse_walk_on_reservations_drop(d1_parse_walk *state, const ev_head *head, const reservations_removal *event);

#endif
