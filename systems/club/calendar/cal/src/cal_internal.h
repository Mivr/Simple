#ifndef CAL_SRC_INTERNAL_H
#define CAL_SRC_INTERNAL_H

#include "systems/club/calendar/cal/cal.h"

enum { CAL_TYPE_VERSION = 1, CAL_NOT_FOUND = CAL_EVENTS_CAP, CAL_TYPE_ROWS = 19 };

enum { CAL_SERIES_NOT_FOUND = CAL_SERIES_CAP, CAL_STATUS_PUBLISHED = 1 };

const ev_type_t *cal_row(uint16_t id);
uint32_t cal_find(const cal_slice_t *s, const uint8_t *id);
bool cal_is_full(const cal_slice_t *s);

uint32_t cal_find_series(const cal_slice_t *s, const uint8_t *id);
bool cal_id_is_zero(const uint8_t *id);
bool cal_has_core(const cal_entry_t *x);
void cal_count_unapplied(cal_slice_t *s);

void cal_emit_reply(rx_emit_t *out, const ev_t *cmd, uint16_t type, const void *payload, size_t n);
void cal_reject(rx_emit_t *out, const ev_t *cmd, const uint8_t *id, uint8_t reason);

void cal_react_event_series(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out);
void cal_react_put_series(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out);
void cal_react_drop_series(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out);
void cal_react_event_gap(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out);
void cal_react_series_gap(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out);

void cal_fold_series_set(cal_slice_t *s, const ev_t *e);
void cal_fold_series_removed(cal_slice_t *s, const ev_t *e);

size_t cal_insert_by_start(const cal_entry_t *x, const cal_entry_t **out, size_t n, size_t cap);
#endif
