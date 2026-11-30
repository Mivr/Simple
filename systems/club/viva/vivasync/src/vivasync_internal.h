#ifndef VIVASYNC_SRC_INTERNAL_H
#define VIVASYNC_SRC_INTERNAL_H

#include "systems/club/viva/vivasync/vivasync.h"

enum {
    VIVA_READ_SYNC = 0,
    VIVA_READ_CARDPAY = 1,
    VIVA_READ_WALLET = 2,
    VIVA_READ_CALENDAR = 3,
    VIVA_READ_NOTIFY = 1,
    VIVA_EVENTS_SCAN = 16,
    VIVA_CAL_PUBLISHED = 1,
    VIVA_CAL_COMPLETED = 2,
    VIVA_SUBJECT_NIGHT_AT = 4,
    VIVA_SUBJECT_NIGHT_BYTES = 4
};

const ev_type_t *viva_root_row(uint16_t type_id);
void viva_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);
void viva_emit_event(rx_emit_t *out, const ev_t *input, ev_t *event);

int64_t viva_window_s(const viva_slice_t *sync);
void viva_fold_ended(viva_slice_t *sync, const ev_t *event);
#endif
