#include "systems/club/icash/icashsync/icashsync.h"

bool icash_status(const void *sync_slice, club_sync_status_t *out) {
    (void)sync_slice;
    (void)out;
    return false;
}

bool icash_running(const icash_slice_t *sync, const cal_slice_t *cal, int64_t now_utc) {
    (void)sync;
    (void)cal;
    (void)now_utc;
    return false;
}

bool icash_pick(const icash_slice_t *sync, const pos_slice_t *catalog, const sales_slice_t *sales,
                const cal_slice_t *cal, int64_t now_utc, icash_started_t *out) {
    (void)sync;
    (void)catalog;
    (void)sales;
    (void)cal;
    (void)now_utc;
    (void)out;
    return false;
}

bool icash_needs_fetch(const icash_slice_t *sync, const sales_slice_t *sales, uint32_t receipt, uint8_t status) {
    (void)sync;
    (void)sales;
    (void)receipt;
    (void)status;
    return false;
}

uint32_t icash_queue_head(const icash_slice_t *sync) {
    (void)sync;
    return 0;
}

uint32_t icash_queue_len(const icash_slice_t *sync) {
    (void)sync;
    return 0;
}

uint32_t icash_skipped(const icash_slice_t *sync) {
    (void)sync;
    return 0;
}
