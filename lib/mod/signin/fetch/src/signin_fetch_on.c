#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/fetch/src/signin_fetch_glue.h"
#include "lib/mod/signin/fetch/src/signin_fetch_rules.h"

static void start(const signin_pace *pace, uint8_t reason, ev_out *out) {
    signin_fetch_status started;
    outcall_want want;
    memset(&started, 0, sizeof started);
    memset(&want, 0, sizeof want);
    started.call = signin_pace_next_call(pace->last_call);
    started.phase = SIGNIN_STARTED;
    started.reason = reason;
    if (!signin_fetch_emit_fetch_status(out, &started)) return;
    want.call = started.call;
    want.service = SIGNIN_FETCH_SERVICE;
    want.operation = SIGNIN_FETCH_OPERATION;
    want.budget_ms = SIGNIN_FETCH_BUDGET_MS;
    want.attempts_max = SIGNIN_FETCH_ATTEMPTS;
    (void)signin_fetch_emit_want(out, &want);
}

void signin_fetch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const signin_pace *pace = signin_fetch_read_pace(view);
    signin_pace_ages aged;
    (void)head;
    if (pace == NULL || pace->in_flight != 0u || !signin_pace_issuer_known(pace)) return;
    aged = signin_pace_ages_after(pace, event->missed);
    if (!signin_pace_due(pace, &aged)) return;
    start(pace, pace->asked != 0u ? (uint8_t)SIGNIN_MANUAL : (uint8_t)SIGNIN_SCHEDULE, out);
}

void signin_fetch_on_issuer(const ev_view *view, const ev_head *head, const signin_issuer *event, ev_out *out) {
    const signin_pace *pace = signin_fetch_read_pace(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    ev_bytes host = {.bytes = tail, .len = tail_bytes};
    (void)head;
    if (pace == NULL || pace->in_flight != 0u || !signin_pace_readable(event->host_bytes, host)) return;
    if (!signin_pace_host_accepted((core_str_t){(const char *)tail, event->host_bytes})) return;
    start(pace, SIGNIN_START, out);
}

void signin_fetch_on_keys_wanted(const ev_view *view, const ev_head *head, const signin_keys_wanted *event,
                                 ev_out *out) {
    const signin_pace *pace = signin_fetch_read_pace(view);
    (void)head;
    if (event->reason != SIGNIN_UNKNOWN_KEY && event->reason != SIGNIN_NO_KEYS) return;
    if (pace == NULL || pace->in_flight != 0u || !signin_pace_issuer_known(pace)) return;
    if (signin_pace_may_trigger(pace)) start(pace, event->reason, out);
}

static void put_part(unsigned char **place, core_str_t part) {
    if (part.len == 0u) return;
    memcpy(*place, part.ptr, part.len);
    *place += part.len;
}

void signin_fetch_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const signin_pace *pace = signin_fetch_read_pace(view);
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(out, &bytes);
    signin_fetch_wire wire;
    unsigned char *place;
    if (pace == NULL || scratch == NULL || bytes < sizeof(signin_fetch_scratch)) return;
    if (event->service != SIGNIN_FETCH_SERVICE || !signin_pace_awaits(pace, event->call)) return;
    if (!signin_fetch_wire_of(pace, event, scratch, &wire)) return;
    wire.fixed.go_seq = head->seq;
    place = signin_fetch_emit_request(out, &wire.fixed,
                                      (uint32_t)(wire.wire.method.len + wire.wire.host.len + wire.wire.path.len));
    if (place == NULL) return;
    put_part(&place, wire.wire.method);
    put_part(&place, wire.wire.host);
    put_part(&place, wire.wire.path);
    ev_commit(out);
}
