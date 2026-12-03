#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static uint32_t length_of(const icash_sync_sync *sync) {
    return sync->queue_len < ICASH_SYNC_QUEUE_CAP ? sync->queue_len : ICASH_SYNC_QUEUE_CAP;
}

uint32_t icash_sync_queue_at(const icash_sync_sync *sync, uint32_t index) {
    return sync->queue[((uint32_t)sync->queue_head + index) % ICASH_SYNC_QUEUE_CAP];
}

bool icash_sync_is_queued(const icash_sync_sync *sync, uint32_t receipt) {
    uint32_t length = length_of(sync);
    for (uint32_t index = 0; index < length; index++) {
        if (icash_sync_queue_at(sync, index) == receipt) return true;
    }
    return false;
}

void icash_sync_queue_push(icash_sync_sync *sync, uint32_t receipt) {
    if (sync->queue_len >= ICASH_SYNC_QUEUE_CAP) return;
    sync->queue[((uint32_t)sync->queue_head + sync->queue_len) % ICASH_SYNC_QUEUE_CAP] = receipt;
    sync->queue_len++;
}

void icash_sync_queue_pop(icash_sync_sync *sync) {
    uint32_t head = sync->queue_head % ICASH_SYNC_QUEUE_CAP;
    if (sync->queue_len == 0) return;
    sync->queue[head] = 0;
    sync->queue_head = (uint16_t)((head + 1u) % ICASH_SYNC_QUEUE_CAP);
    sync->queue_len = (uint16_t)(length_of(sync) - 1u);
}

void icash_sync_remember(icash_sync_sync *sync, uint32_t receipt, uint8_t status) {
    uint32_t place = sync->fetched_next % ICASH_SYNC_FETCHED_CAP;
    sync->fetched[place].receipt = receipt;
    sync->fetched[place].status = status;
    sync->fetched_next = (uint16_t)((place + 1u) % ICASH_SYNC_FETCHED_CAP);
}

uint32_t icash_sync_queue_head(const icash_sync_sync *sync) {
    if (sync == NULL || sync->queue_len == 0) return 0;
    return icash_sync_queue_at(sync, 0);
}

uint32_t icash_sync_queue_len(const icash_sync_sync *sync) {
    return sync == NULL ? 0 : length_of(sync);
}

uint32_t icash_sync_skipped(const icash_sync_sync *sync) {
    return sync == NULL ? 0 : sync->skipped;
}

static bool fetched_as(const icash_sync_sync *sync, uint32_t receipt, bool (*settles)(uint8_t status)) {
    for (uint32_t index = 0; index < ICASH_SYNC_FETCHED_CAP; index++) {
        if (sync->fetched[index].receipt == receipt && settles(sync->fetched[index].status)) return true;
    }
    return false;
}

static bool settles_a_completed_row(uint8_t status) {
    return status == MONEY_RECEIPT_COMPLETE || status == ICASH_SYNC_FETCHED_SKIPPED;
}

static bool settles_a_left_open_receipt(uint8_t status) {
    return status != MONEY_RECEIPT_OPEN;
}

static bool complete_in_sales(const outside_money_money *money, uint32_t receipt) {
    const money_sales_receipt *kept = outside_money_receipt(money, receipt);
    return kept != NULL && kept->status == MONEY_RECEIPT_COMPLETE;
}

bool icash_sync_needs_fetch(const icash_sync_sync *sync, const outside_money_money *money, uint32_t receipt,
                            uint8_t status) {
    if (sync == NULL || money == NULL || receipt == 0 || icash_sync_is_queued(sync, receipt)) return false;
    if (status == MONEY_RECEIPT_COMPLETE) {
        return !complete_in_sales(money, receipt) && !fetched_as(sync, receipt, settles_a_completed_row);
    }
    if (status == MONEY_RECEIPT_OPEN) return !fetched_as(sync, receipt, settles_a_left_open_receipt);
    return false;
}
