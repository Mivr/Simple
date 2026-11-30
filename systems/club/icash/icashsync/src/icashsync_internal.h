#ifndef ICASHSYNC_SRC_INTERNAL_H
#define ICASHSYNC_SRC_INTERNAL_H

#include "systems/club/icash/icashsync/icashsync.h"

enum {
    ICASH_READ_SYNC = 0,
    ICASH_READ_CATALOG = 1,
    ICASH_READ_SALES = 2,
    ICASH_READ_CALENDAR = 3,
    ICASH_STREAK_MAX = 8,
    ICASH_EVENTS_SCAN = 16,
    ICASH_OPEN_SCAN_FRAME = ICASH_OPEN_SCAN / 4,
    ICASH_CAL_PUBLISHED = 1,
    ICASH_CAL_COMPLETED = 2
};

const ev_type_t *icash_root_row(uint16_t id);
void icash_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);

bool icash_is_queued(const icash_slice_t *sync, uint32_t receipt);
uint32_t icash_queue_at(const icash_slice_t *sync, uint32_t index);
void icash_queue_push(icash_slice_t *sync, uint32_t receipt);
void icash_queue_pop(icash_slice_t *sync);
void icash_remember(icash_slice_t *sync, uint32_t receipt, uint8_t status);
uint32_t icash_add_saturating(uint32_t total, uint32_t more);

bool icash_is_list(uint16_t op);
bool icash_is_group_write(uint16_t op);
bool icash_is_write(uint16_t op);

void icash_fold_ended(icash_slice_t *sync, const ev_t *event);
void icash_react_listed(const void *const *slices, const ev_t *event, rx_emit_t *out);
#endif
