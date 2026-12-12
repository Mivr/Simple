#ifndef LIB_MOD_SIGNIN_FETCH_SRC_SIGNIN_FETCH_GLUE_H
#define LIB_MOD_SIGNIN_FETCH_SRC_SIGNIN_FETCH_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    FETCH_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    FETCH_SLOT_ISSUER = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    FETCH_SLOT_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    FETCH_SLOT_NOW = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    FETCH_SLOT_STATUS = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    FETCH_SLOT_FETCHED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    FETCH_SLOT_WANT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    FETCH_SLOT_GO = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    FETCH_SLOT_REQUEST = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    FETCH_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    FETCH_SLOT_RESULT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    FETCH_SLOT_DONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    FETCH_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    FETCH_SLOT_HOLD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13
};

const signin_pace *fetch_read_pace(const ev_view *view);
bool fetch_emit_fetch_status(ev_out *out, const signin_fetch_status *event);
bool fetch_emit_want(ev_out *out, const outcall_want *event);
unsigned char *fetch_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
bool fetch_emit_result(ev_out *out, const outcall_result *event);
unsigned char *fetch_emit_keys_fetched(ev_out *out, const signin_keys_fetched *event, uint32_t tail_bytes);

void fetch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void fetch_on_issuer(const ev_view *view, const ev_head *head, const signin_issuer *event, ev_out *out);
void fetch_on_keys_wanted(const ev_view *view, const ev_head *head, const signin_keys_wanted *event,
                                 ev_out *out);
void fetch_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void fetch_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void fetch_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void fetch_on_fetch_now(const ev_view *view, const ev_head *head, const signin_fetch_now *event, ev_out *out);
void fetch_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void fetch_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void fetch_issuer_decide(const ev_view *view, const ev_head *head, const signin_issuer *event, ev_out *out);
void fetch_wanted_decide(const ev_view *view, const ev_head *head, const signin_keys_wanted *event, ev_out *out);
void fetch_go_decide(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void fetch_answered_decide(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void fetch_done_decide(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
signin_fetch_after *fetch_after_of(ev_out *out);
bool fetch_send_status(ev_out *out, const signin_fetch_status *event);
void fetch_note_keys(ev_out *out);

void fetch_pace_on_issuer(signin_pace *state, const ev_head *head, const signin_issuer *event, ev_bytes tail);
void fetch_pace_on_fetch_now(signin_pace *state, const ev_head *head, const signin_fetch_now *event);
void fetch_pace_on_hold(signin_pace *state, const ev_head *head, const signin_hold *event);
void fetch_pace_on_fetch_status(signin_pace *state, const ev_head *head, const signin_fetch_status *event);
void fetch_pace_on_go(signin_pace *state, const ev_head *head, const outcall_go *event);
void fetch_pace_on_tick(signin_pace *state, const ev_head *head, const clock_tick *event);
void fetch_pace_on_started(signin_pace *state, const ev_head *head, const ev_started *event);
void fetch_pace_on_wake(signin_pace *state, const ev_head *head, const clock_wake *event);

#endif
