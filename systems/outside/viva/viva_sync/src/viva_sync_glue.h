#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_SRC_VIVA_SYNC_GLUE_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_SRC_VIVA_SYNC_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"

enum { VIVA_SYNC_SLOT_RUN_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0 };

const viva_sync_sync *viva_sync_read_sync(const ev_view *view);
const outside_money_money *viva_sync_read_money(const ev_view *view);
const outside_venue_venue *viva_sync_read_venue(const ev_view *view);

bool viva_sync_emit_started(ev_out *out, const viva_started *event);
bool viva_sync_emit_ended(ev_out *out, const viva_ended *event);
bool viva_sync_emit_want(ev_out *out, const outcall_want *event);
bool viva_sync_emit_raise_refused(ev_out *out, const viva_raise_refused *event);
unsigned char *viva_sync_emit_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes);

void viva_sync_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void viva_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void viva_sync_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

void viva_sync_sync_on_started(viva_sync_sync *state, const ev_head *head, const viva_started *event);
void viva_sync_sync_on_ended(viva_sync_sync *state, const ev_head *head, const viva_ended *event);
void viva_sync_sync_on_pull_again(viva_sync_sync *state, const ev_head *head, const viva_pull_again *event);
void viva_sync_sync_on_raise_refused(viva_sync_sync *state, const ev_head *head, const viva_raise_refused *event);
void viva_sync_sync_on_clock_tick(viva_sync_sync *state, const ev_head *head, const clock_tick *event);
void viva_sync_sync_on_outcall_done(viva_sync_sync *state, const ev_head *head, const outcall_done *event);
void viva_sync_sync_on_rt_started(viva_sync_sync *state, const ev_head *head, const ev_started *event);
void viva_sync_sync_on_run_wanted(viva_sync_sync *state, const ev_head *head, const sync_run_wanted *event);
void viva_sync_sync_on_raise(viva_sync_sync *state, const ev_head *head, const notify_raise *event, ev_bytes tail);
void viva_sync_sync_on_opened(viva_sync_sync *state, const ev_head *head, const notify_opened *event, ev_bytes tail);
void viva_sync_sync_on_rejected(viva_sync_sync *state, const ev_head *head, const notify_rejected *event);

#endif
