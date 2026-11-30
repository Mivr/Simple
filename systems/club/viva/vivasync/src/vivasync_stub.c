#include <string.h>

#include "systems/club/viva/vivasync/vivasync.h"

void viva_fold(void *slice, const ev_t *event) {
    (void)slice;
    (void)event;
}

void viva_react_tick(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    (void)slices;
    (void)event;
    (void)out;
}

void viva_react_done(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    (void)slices;
    (void)event;
    (void)out;
}

bool viva_status(const void *sync_slice, club_sync_status_t *out) {
    (void)sync_slice;
    (void)out;
    return false;
}

bool viva_running(const viva_slice_t *sync, const cardpay_slice_t *cardpay, const cal_slice_t *cal, int64_t now_utc) {
    (void)sync;
    (void)cardpay;
    (void)cal;
    (void)now_utc;
    return false;
}

bool viva_pick(const viva_slice_t *sync, const cardpay_slice_t *cardpay, const wallet_slice_t *wallet,
               const cal_slice_t *cal, int64_t now_utc, viva_started_t *out) {
    (void)sync;
    (void)cardpay;
    (void)wallet;
    (void)cal;
    (void)now_utc;
    (void)out;
    return false;
}

int64_t viva_pass_mark(int64_t pass_to_utc, int64_t pass_started_utc) {
    (void)pass_to_utc;
    (void)pass_started_utc;
    return 0;
}

bool viva_failing_due(const viva_slice_t *sync, int64_t now_utc) {
    (void)sync;
    (void)now_utc;
    return false;
}

void viva_failing_subject(int64_t failing_since_utc, uint8_t subject[CLUB_ID_BYTES]) {
    (void)failing_since_utc;
    if (subject != NULL) memset(subject, 0, CLUB_ID_BYTES);
}
