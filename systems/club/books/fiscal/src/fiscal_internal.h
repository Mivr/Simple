#ifndef FISCAL_SRC_INTERNAL_H
#define FISCAL_SRC_INTERNAL_H

#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/books/monthend/monthend.h"

enum { FISCAL_VALID = 0, FISCAL_KINDS = 2, FISCAL_SOURCES = 2, FISCAL_EURO = 978 };

typedef struct {
    const fiscal_report_t *report[FISCAL_KINDS][FISCAL_SOURCES];
} fiscal_held_t;

const ev_type_t *fiscal_row(uint16_t type_id);
bool fiscal_all_zero(const void *bytes, size_t count);
bool fiscal_month_ok(int32_t month_day);
int64_t fiscal_magnitude(int64_t cents);
uint8_t fiscal_held_bit(uint8_t kind, uint8_t source);

uint8_t fiscal_device_problem(const fiscal_device_t *device);
bool fiscal_fixed_equal(const fiscal_device_t *held, const fiscal_device_t *device);
bool fiscal_serial_overlaps(const fiscal_slice_t *slice, const fiscal_device_t *device);
uint8_t fiscal_report_field_problem(const fiscal_report_t *report);
uint8_t fiscal_report_range_problem(const fiscal_report_t *report);

uint32_t fiscal_devices_used(const fiscal_slice_t *slice);
uint32_t fiscal_reports_used(const fiscal_slice_t *slice);
uint32_t fiscal_report_at(const fiscal_slice_t *slice, const fiscal_report_t *key);
bool fiscal_same_key(const fiscal_report_t *left, const fiscal_report_t *right);
const fiscal_report_t *fiscal_report_any(const fiscal_slice_t *slice, uint8_t device, uint8_t kind, int32_t month_day,
                                         uint8_t source);
void fiscal_hold(const fiscal_slice_t *slice, uint8_t device, int32_t month_day, fiscal_held_t *held);
int64_t fiscal_group_vat(int64_t turnover, uint16_t rate);

void fiscal_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);
void fiscal_refuse(rx_emit_t *out, const ev_t *command, const fiscal_rejected_t *rejected);
void fiscal_react_device(const fiscal_slice_t *slice, const ev_t *command, rx_emit_t *out);
void fiscal_react_report(const fiscal_slice_t *slice, const monthend_slice_t *monthend, const ev_t *command,
                         rx_emit_t *out);
#endif
