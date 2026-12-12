#ifndef SYSTEMS_OUTSIDE_D1_D1_SYNC_SRC_D1_SYNC_GLUE_H
#define SYSTEMS_OUTSIDE_D1_D1_SYNC_SRC_D1_SYNC_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/d1/d1_sync/d1_sync.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum { D1_SYNC_SLOT_RUN_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0 };

const d1_sync_sync *d1_sync_read_sync(const ev_view *view);
const outside_venue_venue *d1_sync_read_venue(const ev_view *view);

bool d1_sync_emit_started(ev_out *out, const d1_started *event);
bool d1_sync_emit_ended(ev_out *out, const d1_ended *event);
bool d1_sync_emit_unsure(ev_out *out, const d1_unsure *event);
bool d1_sync_emit_want(ev_out *out, const outcall_want *event);
bool d1_sync_emit_apply(ev_out *out, const reservations_outcome *event);
bool d1_sync_emit_fail(ev_out *out, const reservations_outcome *event);

void d1_sync_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void d1_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void d1_sync_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void d1_sync_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void d1_sync_on_pull_again(const ev_view *view, const ev_head *head, const d1_pull_again *event, ev_out *out);
void d1_sync_on_run_wanted(const ev_view *view, const ev_head *head, const sync_run_wanted *event, ev_out *out);
void d1_sync_on_requested(const ev_view *view, const ev_head *head, const reservations_requested *event, ev_out *out);
void d1_sync_on_applied(const ev_view *view, const ev_head *head, const reservations_outcome *event, ev_out *out);
void d1_sync_on_failed(const ev_view *view, const ev_head *head, const reservations_outcome *event, ev_out *out);
void d1_sync_on_forgotten(const ev_view *view, const ev_head *head, const reservations_forgotten *event, ev_out *out);
void d1_sync_on_resv_set(const ev_view *view, const ev_head *head, const reservations_core *event, ev_out *out);
void d1_sync_done_decide(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void d1_sync_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

void d1_sync_sync_on_started(d1_sync_sync *state, const ev_head *head, const d1_started *event);
void d1_sync_sync_on_ended(d1_sync_sync *state, const ev_head *head, const d1_ended *event);
void d1_sync_sync_on_unsure(d1_sync_sync *state, const ev_head *head, const d1_unsure *event);
void d1_sync_sync_on_pull_again(d1_sync_sync *state, const ev_head *head, const d1_pull_again *event);
void d1_sync_sync_on_clock_tick(d1_sync_sync *state, const ev_head *head, const clock_tick *event);
void d1_sync_sync_on_rt_started(d1_sync_sync *state, const ev_head *head, const ev_started *event);
void d1_sync_sync_on_run_wanted(d1_sync_sync *state, const ev_head *head, const sync_run_wanted *event);
void d1_sync_sync_on_apply(d1_sync_sync *state, const ev_head *head, const reservations_outcome *event);
void d1_sync_sync_on_fail(d1_sync_sync *state, const ev_head *head, const reservations_outcome *event);
void d1_sync_sync_on_clock_wake(d1_sync_sync *state, const ev_head *head, const clock_wake *event);

typedef struct d1_sync_after {
    d1_sync_sync sync;
    ev_head head;
    bool begun;
    uint8_t reserved[7];
} d1_sync_after;

_Static_assert(sizeof(d1_sync_after) <= D1_SYNC_SCRATCH_BYTES, "the scratch holds a copy of the state");

d1_sync_after *d1_sync_begin(const ev_view *view, const ev_head *head, ev_out *out);
d1_sync_after *d1_sync_after_of(ev_out *out);
void d1_sync_after_started(ev_out *out, const d1_started *event);
void d1_sync_after_ended(ev_out *out, const d1_ended *event);
void d1_sync_after_unsure(ev_out *out, const d1_unsure *event);
void d1_sync_after_apply(ev_out *out, const reservations_outcome *event);
void d1_sync_after_fail(ev_out *out, const reservations_outcome *event);
void d1_sync_post_step(const ev_view *view, const ev_head *head, ev_out *out);
void d1_sync_post_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

#endif
