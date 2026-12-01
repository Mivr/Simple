#include "systems/club/books/fiscal/fiscal.h"

const fiscal_device_t *fiscal_device(const fiscal_slice_t *slice, uint8_t device) {
    (void)slice;
    (void)device;
    return NULL;
}

size_t fiscal_devices(const fiscal_slice_t *slice, const fiscal_device_t **out, size_t cap) {
    (void)slice;
    (void)out;
    (void)cap;
    return 0;
}

const fiscal_device_t *fiscal_device_by_serial(const fiscal_slice_t *slice, core_str_t serial, int32_t day) {
    (void)slice;
    (void)serial;
    (void)day;
    return NULL;
}

bool fiscal_active(const fiscal_slice_t *slice, uint8_t device, int32_t month_day) {
    (void)slice;
    (void)device;
    (void)month_day;
    return false;
}

const fiscal_report_t *fiscal_report(const fiscal_slice_t *slice, uint8_t device, uint8_t kind, int32_t month_day,
                                     uint16_t currency, uint8_t source) {
    (void)slice;
    (void)device;
    (void)kind;
    (void)month_day;
    (void)currency;
    (void)source;
    return NULL;
}

bool fiscal_vat_ok(const fiscal_report_t *report) {
    (void)report;
    return false;
}
