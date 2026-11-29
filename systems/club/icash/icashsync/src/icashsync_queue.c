#include "systems/club/icash/icashsync/src/icashsync_internal.h"

uint32_t icash_queue_at(const icash_slice_t *sync, uint32_t index) {
    return sync->queue[(sync->queue_head + index) % ICASH_QUEUE_CAP];
}

bool icash_is_queued(const icash_slice_t *sync, uint32_t receipt) {
    uint32_t index;
    for (index = 0; index < sync->queue_len && index < ICASH_QUEUE_CAP; index++) {
        if (icash_queue_at(sync, index) == receipt) return true;
    }
    return false;
}

void icash_queue_push(icash_slice_t *sync, uint32_t receipt) {
    if (sync->queue_len >= ICASH_QUEUE_CAP) return;
    sync->queue[(sync->queue_head + sync->queue_len) % ICASH_QUEUE_CAP] = receipt;
    sync->queue_len++;
}

void icash_queue_pop(icash_slice_t *sync) {
    if (sync->queue_len == 0) return;
    sync->queue[sync->queue_head % ICASH_QUEUE_CAP] = 0;
    sync->queue_head = (uint16_t)((sync->queue_head + 1u) % ICASH_QUEUE_CAP);
    sync->queue_len--;
}

void icash_remember(icash_slice_t *sync, uint32_t receipt, uint8_t status) {
    uint16_t at = (uint16_t)(sync->fetched_next % ICASH_FETCHED_CAP);
    sync->fetched[at].receipt = receipt;
    sync->fetched[at].status = status;
    sync->fetched_next = (uint16_t)((at + 1u) % ICASH_FETCHED_CAP);
}

uint32_t icash_add_saturating(uint32_t total, uint32_t more) {
    return more > UINT32_MAX - total ? UINT32_MAX : total + more;
}

uint32_t icash_queue_head(const icash_slice_t *sync) {
    if (sync == NULL || sync->queue_len == 0) return 0;
    return icash_queue_at(sync, 0);
}

uint32_t icash_queue_len(const icash_slice_t *sync) {
    return sync == NULL ? 0 : sync->queue_len;
}

uint32_t icash_skipped(const icash_slice_t *sync) {
    return sync == NULL ? 0 : sync->skipped;
}
