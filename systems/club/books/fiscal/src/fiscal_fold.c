#include <string.h>

#include "systems/club/books/fiscal/src/fiscal_internal.h"

static void count_rejected(fiscal_slice_t *slice) {
    if (slice->n_rejected < UINT32_MAX) slice->n_rejected++;
}

static bool device_fact_ok(const fiscal_slice_t *slice, const fiscal_device_t *device) {
    uint32_t used = fiscal_devices_used(slice);
    if (fiscal_device_problem(device) != FISCAL_VALID) return false;
    return device->device >= 1 && device->device <= used + 1u && device->device <= FISCAL_DEVICES_CAP;
}

static void fold_device(fiscal_slice_t *slice, const ev_t *event) {
    fiscal_device_t device;
    uint32_t used = fiscal_devices_used(slice);
    if (!ev_get(event, fiscal_row(FISCAL_DEVICE_SET), &device, sizeof device) || !device_fact_ok(slice, &device)) {
        count_rejected(slice);
        return;
    }
    slice->devices[device.device - 1u] = device;
    if (device.device > used) slice->n_devices = device.device;
}

static bool report_fact_ok(const fiscal_slice_t *slice, const fiscal_report_t *report) {
    if (fiscal_report_field_problem(report) != FISCAL_VALID) return false;
    if (fiscal_report_range_problem(report) != FISCAL_VALID) return false;
    return fiscal_device(slice, report->device) != NULL;
}

static void insert_report(fiscal_slice_t *slice, uint32_t position, const fiscal_report_t *report) {
    uint32_t used = fiscal_reports_used(slice);
    fiscal_report_t *row = &slice->reports[position];
    memmove(row + 1, row, (size_t)(used - position) * sizeof *row);
    *row = *report;
    slice->n_reports = used + 1u;
}

static void fold_report(fiscal_slice_t *slice, const ev_t *event) {
    fiscal_report_t report;
    uint32_t used = fiscal_reports_used(slice), position;
    if (!ev_get(event, fiscal_row(FISCAL_REPORT_SET), &report, sizeof report) || !report_fact_ok(slice, &report)) {
        count_rejected(slice);
        return;
    }
    position = fiscal_report_at(slice, &report);
    if (position < used && fiscal_same_key(&slice->reports[position], &report)) {
        slice->reports[position] = report;
        return;
    }
    if (used >= FISCAL_REPORTS_CAP) {
        count_rejected(slice);
        return;
    }
    insert_report(slice, position, &report);
}

void fiscal_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case FISCAL_DEVICE_SET: fold_device(slice, event); break;
    case FISCAL_REPORT_SET: fold_report(slice, event); break;
    case FISCAL_REJECTED: count_rejected(slice); break;
    default: break;
    }
}
