#include <string.h>

#include "systems/club/access/keysync/keysync.h"

#include "systems/club/access/keysync/src/keysync_internal.h"

enum { RETRY_AFTER_CAP_S = 3600 };

static int64_t larger(int64_t a, int64_t b) { return a > b ? a : b; }

static int64_t smaller(int64_t a, int64_t b) { return a < b ? a : b; }

bool keysync_waited(int64_t now_utc, int64_t since_utc, int64_t gap_s) {
    return now_utc < since_utc || (uint64_t)now_utc - (uint64_t)since_utc >= (uint64_t)gap_s;
}

int64_t keysync_backoff_s(uint8_t failures) {
    int64_t wait = KEYSYNC_BACKOFF_FIRST_S;
    if (failures == 0) {
        return 0;
    }
    for (uint8_t doubled = 1; doubled < failures && wait < KEYSYNC_BACKOFF_MAX_S; doubled++) {
        wait *= 2;
    }
    return smaller(wait, KEYSYNC_BACKOFF_MAX_S);
}

int64_t keysync_wait_s(const keysync_slice_t *s) {
    if (s == NULL || s->failures == 0) {
        return 0;
    }
    return larger(keysync_backoff_s(s->failures), smaller(s->retry_after_s, RETRY_AFTER_CAP_S));
}

static bool keys_are_old(const keysync_slice_t *s, int64_t now_utc) {
    return s->last_ok_utc == 0 || keysync_waited(now_utc, s->last_ok_utc, KEYSYNC_PERIOD_S);
}

bool keysync_due(const keysync_slice_t *s, int64_t now_utc) {
    if (s == NULL || now_utc <= 0) {
        return false;
    }
    if (s->asked) {
        return true;
    }
    if (s->failures == 0) {
        return keys_are_old(s, now_utc);
    }
    return keysync_waited(now_utc, s->started_utc, keysync_wait_s(s));
}

bool keysync_may_trigger(const keysync_slice_t *s, int64_t now_utc) {
    if (s == NULL || now_utc <= 0) {
        return false;
    }
    return s->started_utc == 0 ||
           keysync_waited(now_utc, s->started_utc, larger(KEYSYNC_TRIGGER_GAP_S, keysync_wait_s(s)));
}

bool keysync_status(const void *sync_slice, club_sync_status_t *out) {
    const keysync_slice_t *s = sync_slice;
    if (s == NULL || out == NULL) {
        return false;
    }
    memset(out, 0, sizeof *out);
    out->last_ok_utc = s->last_ok_utc;
    out->last_failure_utc = s->last_failure_utc;
    out->last_outcome = s->last_outcome;
    out->in_flight = s->in_flight != 0;
    return true;
}

static bool reason_may_be_wanted(keysync_reason_t reason) {
    return reason == KEYSYNC_REASON_START || reason == KEYSYNC_REASON_UNKNOWN_KEY || reason == KEYSYNC_REASON_NO_KEYS;
}

bool keysync_make_wanted(ev_t *command, int64_t now_utc, keysync_reason_t reason) {
    keysync_wanted_t wanted;
    if (command == NULL || now_utc <= 0 || !reason_may_be_wanted(reason)) {
        return false;
    }
    memset(&wanted, 0, sizeof wanted);
    wanted.now_utc = now_utc;
    wanted.reason = (uint8_t)reason;
    return ev_put(command, keysync_row(KEYSYNC_WANTED), &wanted, sizeof wanted);
}
