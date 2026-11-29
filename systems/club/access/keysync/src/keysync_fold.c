#include "systems/club/access/keysync/keysync.h"

#include "systems/club/access/keysync/src/keysync_internal.h"

enum { FAILURES_CAP = UINT8_MAX };

static void fold_asked(keysync_slice_t *s, const ev_t *e) {
    keysync_asked_t asked;
    if (ev_get(e, keysync_row(KEYSYNC_ASKED), &asked, sizeof asked)) {
        s->asked = 1;
    }
}

static void fold_started(keysync_slice_t *s, const ev_t *e) {
    keysync_started_t started;
    if (!ev_get(e, keysync_row(KEYSYNC_STARTED), &started, sizeof started)) {
        return;
    }
    s->last_call = started.call;
    s->in_flight = started.call;
    s->reason = started.reason;
    s->started_utc = started.started_utc;
    s->asked = 0;
}

static void fold_success(keysync_slice_t *s, const keysync_ended_t *ended, int64_t at_utc) {
    s->last_ok_utc = at_utc;
    s->failures = 0;
    s->n_keys = ended->n_keys;
    s->n_skipped = ended->n_skipped;
}

static void fold_failure(keysync_slice_t *s, const keysync_ended_t *ended, int64_t at_utc) {
    s->last_failure_utc = at_utc;
    s->last_outcome = ended->outcome;
    s->last_http_status = ended->http_status;
    s->retry_after_s = ended->retry_after_s;
    if (s->failures < FAILURES_CAP) {
        s->failures++;
    }
    s->failed_fetches++;
}

static void fold_ended(keysync_slice_t *s, const ev_t *e) {
    keysync_ended_t ended;
    if (!ev_get(e, keysync_row(KEYSYNC_ENDED), &ended, sizeof ended)) {
        return;
    }
    if (s->in_flight == 0 || ended.call != s->in_flight) {
        return;
    }
    s->in_flight = 0;
    s->fetches++;
    if (ended.outcome == CLUB_NET_OK) {
        fold_success(s, &ended, ended.ended_utc != 0 ? ended.ended_utc : s->started_utc);
    } else {
        fold_failure(s, &ended, ended.ended_utc != 0 ? ended.ended_utc : s->started_utc);
    }
}

void keysync_fold(void *slice, const ev_t *e) {
    if (slice == NULL || e == NULL) {
        return;
    }
    if (e->h.type == KEYSYNC_ASKED) {
        fold_asked(slice, e);
    } else if (e->h.type == KEYSYNC_STARTED) {
        fold_started(slice, e);
    } else if (e->h.type == KEYSYNC_ENDED) {
        fold_ended(slice, e);
    }
}
