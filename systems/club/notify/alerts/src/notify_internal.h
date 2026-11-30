#ifndef NOTIFY_INTERNAL_H
#define NOTIFY_INTERNAL_H

#include "systems/club/notify/alerts/alerts.h"

const ev_type_t *notify_row(uint16_t type);
bool notify_all_zero(const void *bytes, size_t count);

uint32_t notify_index_find(const notify_slice_t *slice, uint16_t kind, const uint8_t subject[CLUB_ID_BYTES]);
void notify_index_insert(notify_slice_t *slice, uint16_t kind, const uint8_t subject[CLUB_ID_BYTES],
                         uint16_t notification);

void notify_reply(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);
void notify_refuse(rx_emit_t *out, const ev_t *input, uint32_t notification, uint8_t reason);

void notify_react_note(const notify_slice_t *slice, const notify_notes_t *notes, const ev_t *input,
                       rx_emit_t *out);
#endif
