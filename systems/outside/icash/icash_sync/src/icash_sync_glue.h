#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_SRC_ICASH_SYNC_GLUE_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_SRC_ICASH_SYNC_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/icash_sync/icash_sync.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { ICASH_SYNC_SLOT_RUN_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0 };

const icash_sync_sync *icash_sync_read_sync(const ev_view *view);
const outside_money_money *icash_sync_read_money(const ev_view *view);
const outside_venue_venue *icash_sync_read_venue(const ev_view *view);

bool icash_sync_emit_started(ev_out *out, const icash_started *event);
bool icash_sync_emit_ended(ev_out *out, const icash_ended *event);
bool icash_sync_emit_queued(ev_out *out, const icash_queued *event);
bool icash_sync_emit_unsure(ev_out *out, const icash_unsure *event);
bool icash_sync_emit_want(ev_out *out, const outcall_want *event);
bool icash_sync_emit_change_done(ev_out *out, const pos_change_done *event);
bool icash_sync_emit_change_refused(ev_out *out, const pos_failure *event);
bool icash_sync_emit_category_done(ev_out *out, const pos_category_done *event);
bool icash_sync_emit_category_refused(ev_out *out, const pos_failure *event);

void icash_sync_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void icash_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void icash_sync_on_listed(const ev_view *view, const ev_head *head, const icash_listed *event, ev_out *out);
void icash_sync_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void icash_sync_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void icash_sync_on_pull_again(const ev_view *view, const ev_head *head, const icash_pull_again *event, ev_out *out);
void icash_sync_on_run_wanted(const ev_view *view, const ev_head *head, const sync_run_wanted *event, ev_out *out);
void icash_sync_on_group_set(const ev_view *view, const ev_head *head, const pos_group *event, ev_out *out);
void icash_sync_on_change_set(const ev_view *view, const ev_head *head, const pos_change_set *event, ev_out *out);
void icash_sync_on_category_set(const ev_view *view, const ev_head *head, const pos_category_set *event, ev_out *out);
void icash_sync_on_category_change_set(const ev_view *view, const ev_head *head, const pos_category_change_set *event,
                                       ev_out *out);
void icash_sync_on_category_applied(const ev_view *view, const ev_head *head, const pos_category_applied *event,
                                    ev_out *out);
void icash_sync_on_event_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out);

void icash_sync_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void icash_sync_done_decide(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void icash_sync_listed_decide(const ev_view *view, const ev_head *head, const icash_listed *event, ev_out *out);
void icash_sync_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

typedef struct icash_sync_after {
    icash_sync_sync sync;
    ev_head head;
    bool begun;
    uint8_t reserved[7];
} icash_sync_after;

_Static_assert(sizeof(icash_sync_after) <= ICASH_SYNC_SCRATCH_BYTES, "the copy of the state fits the scratch");

icash_sync_after *icash_sync_begin(const ev_view *view, const ev_head *head, ev_out *out);
icash_sync_after *icash_sync_after_of(ev_out *out);
void icash_sync_after_started(ev_out *out, const icash_started *event);
void icash_sync_after_ended(ev_out *out, const icash_ended *event);
void icash_sync_after_queued(ev_out *out, const icash_queued *event);
void icash_sync_after_unsure(ev_out *out, const icash_unsure *event);

void icash_sync_sync_on_started(icash_sync_sync *state, const ev_head *head, const icash_started *event);
void icash_sync_sync_on_ended(icash_sync_sync *state, const ev_head *head, const icash_ended *event);
void icash_sync_sync_on_queued(icash_sync_sync *state, const ev_head *head, const icash_queued *event);
void icash_sync_sync_on_unsure(icash_sync_sync *state, const ev_head *head, const icash_unsure *event);
void icash_sync_sync_on_refusal_text(icash_sync_sync *state, const ev_head *head, const icash_refusal_text *event);
void icash_sync_sync_on_pull_again(icash_sync_sync *state, const ev_head *head, const icash_pull_again *event);
void icash_sync_sync_on_clock_tick(icash_sync_sync *state, const ev_head *head, const clock_tick *event);
void icash_sync_sync_on_clock_wake(icash_sync_sync *state, const ev_head *head, const clock_wake *event);
void icash_sync_sync_on_rt_started(icash_sync_sync *state, const ev_head *head, const ev_started *event);
void icash_sync_sync_on_run_wanted(icash_sync_sync *state, const ev_head *head, const sync_run_wanted *event);
void icash_sync_sync_on_change_done(icash_sync_sync *state, const ev_head *head, const pos_change_done *event);
void icash_sync_sync_on_change_refused(icash_sync_sync *state, const ev_head *head, const pos_failure *event);
void icash_sync_sync_on_category_done(icash_sync_sync *state, const ev_head *head, const pos_category_done *event);
void icash_sync_sync_on_category_refused(icash_sync_sync *state, const ev_head *head, const pos_failure *event);

#endif
