#include <string.h>

#include "systems/club/access/keysync/keysync.h"

#include "systems/club/access/keysync/src/keysync_internal.h"
#include "systems/club/access/keywire/keywire.h"

void keysync_emit(rx_emit_t *out, const ev_t *cause, uint16_t type, const void *payload, size_t n) {
    ev_t e;
    const ev_type_t *row = keysync_row(type);
    if (row == NULL || !ev_put(&e, row, payload, n)) {
        return;
    }
    e.h.corr = cause->h.corr;
    e.h.mono_ms = cause->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = e;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

static uint32_t next_call(uint32_t last_call) { return last_call == UINT32_MAX ? 1u : last_call + 1u; }

static void start(const keysync_slice_t *s, const ev_t *cause, keysync_reason_t reason, int64_t now_utc,
                  rx_emit_t *out) {
    keysync_started_t started;
    club_net_wanted_t wanted;
    keywire_fetch_arg_t arg;
    memset(&started, 0, sizeof started);
    memset(&wanted, 0, sizeof wanted);
    memset(&arg, 0, sizeof arg);
    started.call = next_call(s->last_call);
    started.reason = (uint8_t)reason;
    started.started_utc = now_utc;
    arg.started_utc = now_utc;
    wanted.call = started.call;
    wanted.op = KEYWIRE_OP_FETCH;
    wanted.adapter = CLUB_ADAPTER_ACCESS;
    wanted.deadline_ms = KEYSYNC_DEADLINE_MS;
    memcpy(wanted.arg, &arg, sizeof arg);
    keysync_emit(out, cause, KEYSYNC_STARTED, &started, sizeof started);
    keysync_emit(out, cause, CLUB_NET_WANTED, &wanted, sizeof wanted);
}

static void on_tick(const keysync_slice_t *s, const ev_t *e, rx_emit_t *out) {
    club_tick_t tick;
    if (!ev_get(e, keysync_row(CLUB_TICK), &tick, sizeof tick)) {
        return;
    }
    if (s->in_flight == 0 && keysync_due(s, tick.now_utc)) {
        start(s, e, s->asked ? KEYSYNC_REASON_MANUAL : KEYSYNC_REASON_SCHEDULE, tick.now_utc, out);
    }
}

static void on_sync_now(const keysync_slice_t *s, const ev_t *e, rx_emit_t *out) {
    club_sync_now_t now;
    keysync_asked_t asked;
    if (!ev_get(e, keysync_row(CLUB_SYNC_NOW), &now, sizeof now)) {
        return;
    }
    if (now.adapter != CLUB_ADAPTER_ACCESS || s->in_flight != 0 || s->asked != 0) {
        return;
    }
    memset(&asked, 0, sizeof asked);
    asked.reason = KEYSYNC_REASON_MANUAL;
    keysync_emit(out, e, KEYSYNC_ASKED, &asked, sizeof asked);
}

static bool wanted_may_start(const keysync_slice_t *s, const keysync_wanted_t *w) {
    if (w->now_utc <= 0 || s->in_flight != 0) {
        return false;
    }
    if (w->reason == KEYSYNC_REASON_START) {
        return true;
    }
    bool triggered = w->reason == KEYSYNC_REASON_UNKNOWN_KEY || w->reason == KEYSYNC_REASON_NO_KEYS;
    return triggered && keysync_may_trigger(s, w->now_utc);
}

static void on_wanted(const keysync_slice_t *s, const ev_t *e, rx_emit_t *out) {
    keysync_wanted_t wanted;
    if (ev_get(e, keysync_row(KEYSYNC_WANTED), &wanted, sizeof wanted) && wanted_may_start(s, &wanted)) {
        start(s, e, (keysync_reason_t)wanted.reason, wanted.now_utc, out);
    }
}

static void end_call(const club_net_done_t *done, const ev_t *e, rx_emit_t *out) {
    keysync_ended_t ended;
    keywire_done_t result;
    memset(&ended, 0, sizeof ended);
    memcpy(&result, done->arg, sizeof result);
    ended.call = done->call;
    ended.outcome = done->outcome;
    ended.n_keys = result.n_keys;
    ended.n_skipped = result.n_skipped;
    ended.n_dropped = result.n_dropped;
    ended.http_status = done->http_status;
    ended.doc_rc = result.doc_rc;
    ended.retry_after_s = done->retry_after_s;
    ended.ended_utc = done->now_utc;
    keysync_emit(out, e, KEYSYNC_ENDED, &ended, sizeof ended);
}

static void on_done(const keysync_slice_t *s, const ev_t *e, rx_emit_t *out) {
    club_net_done_t done;
    if (!ev_get(e, keysync_row(CLUB_NET_DONE), &done, sizeof done)) {
        return;
    }
    if (done.adapter == CLUB_ADAPTER_ACCESS && s->in_flight != 0 && done.call == s->in_flight) {
        end_call(&done, e, out);
    }
}

void keysync_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const keysync_slice_t *s;
    if (slices == NULL || slices[0] == NULL || e == NULL || out == NULL) {
        return;
    }
    s = slices[0];
    if (e->h.type == CLUB_TICK) {
        on_tick(s, e, out);
    } else if (e->h.type == CLUB_SYNC_NOW) {
        on_sync_now(s, e, out);
    } else if (e->h.type == KEYSYNC_WANTED) {
        on_wanted(s, e, out);
    } else if (e->h.type == CLUB_NET_DONE) {
        on_done(s, e, out);
    }
}
