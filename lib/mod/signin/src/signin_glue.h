#ifndef LIB_MOD_SIGNIN_SRC_SIGNIN_GLUE_H
#define LIB_MOD_SIGNIN_SRC_SIGNIN_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/signin/signin.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    SIGNIN_SLOT_RECEIVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    SIGNIN_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    SIGNIN_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    SIGNIN_SLOT_ISSUER = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    SIGNIN_SLOT_FETCHED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    SIGNIN_SLOT_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    SIGNIN_SLOT_LINE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    SIGNIN_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7
};

const signin_limiter *signin_read_limiter(const ev_view *view);
const signin_store *signin_read_keys(const ev_view *view);
bool signin_emit_keys_wanted(ev_out *out, const signin_keys_wanted *event);
unsigned char *signin_emit_line(ev_out *out, const io_line *event, uint32_t tail_bytes);

void signin_on_received(const ev_view *view, const ev_head *head, const http_received *event, ev_out *out);
void signin_on_refused(const ev_view *view, const ev_head *head, const http_refused *event, ev_out *out);
void signin_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void signin_post_request(const ev_view *view, const caller_check *check, ev_out *out);

void signin_keys_on_issuer(signin_store *state, const ev_head *head, const signin_issuer *event, ev_bytes tail);
void signin_keys_on_fetched(signin_store *state, const ev_head *head, const signin_keys_fetched *event, ev_bytes tail);
void signin_keys_on_tick(signin_store *state, const ev_head *head, const clock_tick *event);
void signin_keys_on_started(signin_store *state, const ev_head *head, const ev_started *event);

void signin_limiter_on_received(signin_limiter *state, const ev_head *head, const http_received *event);
void signin_limiter_on_refused(signin_limiter *state, const ev_head *head, const http_refused *event);
void signin_limiter_on_tick(signin_limiter *state, const ev_head *head, const clock_tick *event);
void signin_limiter_on_started(signin_limiter *state, const ev_head *head, const ev_started *event);
void signin_limiter_on_wake(signin_limiter *state, const ev_head *head, const clock_wake *event);

#endif
