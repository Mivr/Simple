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
    SIGNIN_FETCH_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    SIGNIN_FETCH_SLOT_ISSUER = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    SIGNIN_FETCH_SLOT_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    SIGNIN_FETCH_SLOT_NOW = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    SIGNIN_FETCH_SLOT_STATUS = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    SIGNIN_FETCH_SLOT_FETCHED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    SIGNIN_FETCH_SLOT_WANT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    SIGNIN_FETCH_SLOT_GO = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    SIGNIN_FETCH_SLOT_REQUEST = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    SIGNIN_FETCH_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    SIGNIN_FETCH_SLOT_RESULT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    SIGNIN_FETCH_SLOT_DONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11
};

const signin_pace *signin_fetch_read_pace(const ev_view *view);
bool signin_fetch_emit_fetch_status(ev_out *out, const signin_fetch_status *event);
bool signin_fetch_emit_want(ev_out *out, const outcall_want *event);
unsigned char *signin_fetch_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
bool signin_fetch_emit_result(ev_out *out, const outcall_result *event);
unsigned char *signin_fetch_emit_keys_fetched(ev_out *out, const signin_keys_fetched *event, uint32_t tail_bytes);

void signin_fetch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void signin_fetch_on_issuer(const ev_view *view, const ev_head *head, const signin_issuer *event, ev_out *out);
void signin_fetch_on_keys_wanted(const ev_view *view, const ev_head *head, const signin_keys_wanted *event,
                                 ev_out *out);
void signin_fetch_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void signin_fetch_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void signin_fetch_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);

void signin_fetch_pace_on_issuer(signin_pace *state, const ev_head *head, const signin_issuer *event, ev_bytes tail);
void signin_fetch_pace_on_fetch_now(signin_pace *state, const ev_head *head, const signin_fetch_now *event);
void signin_fetch_pace_on_fetch_status(signin_pace *state, const ev_head *head, const signin_fetch_status *event);
void signin_fetch_pace_on_go(signin_pace *state, const ev_head *head, const outcall_go *event);
void signin_fetch_pace_on_tick(signin_pace *state, const ev_head *head, const clock_tick *event);
void signin_fetch_pace_on_started(signin_pace *state, const ev_head *head, const ev_started *event);

#endif
