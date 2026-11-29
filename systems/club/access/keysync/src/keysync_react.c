#include "systems/club/access/keysync/keysync.h"

void keysync_fold(void *slice, const ev_t *e) {
    (void)slice;
    (void)e;
}

void keysync_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    (void)e;
    (void)out;
}

int64_t keysync_backoff_s(uint8_t failures) {
    (void)failures;
    return KEYSYNC_BACKOFF_MAX_S;
}

int64_t keysync_wait_s(const keysync_slice_t *s) {
    (void)s;
    return KEYSYNC_BACKOFF_MAX_S;
}

bool keysync_due(const keysync_slice_t *s, int64_t now_utc) {
    (void)s;
    (void)now_utc;
    return false;
}

bool keysync_may_trigger(const keysync_slice_t *s, int64_t now_utc) {
    (void)s;
    (void)now_utc;
    return false;
}

bool keysync_status(const void *sync_slice, club_sync_status_t *out) {
    (void)sync_slice;
    (void)out;
    return false;
}

bool keysync_make_wanted(ev_t *command, int64_t now_utc, keysync_reason_t reason) {
    (void)command;
    (void)now_utc;
    (void)reason;
    return false;
}
