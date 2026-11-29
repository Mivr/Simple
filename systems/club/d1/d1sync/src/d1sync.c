#include "systems/club/d1/d1sync/d1sync.h"

void d1sync_fold(void *slice, const ev_t *e) {
    (void)slice;
    (void)e;
}

void d1sync_tick_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    (void)e;
    (void)out;
}

void d1sync_done_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    (void)e;
    (void)out;
}

bool d1sync_status(const void *sync_slice, club_sync_status_t *out) {
    (void)sync_slice;
    (void)out;
    return false;
}
