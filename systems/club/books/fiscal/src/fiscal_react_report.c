#include <string.h>

#include "systems/club/books/fiscal/src/fiscal_internal.h"

static uint8_t device_field_problem(const fiscal_report_t *report, const fiscal_device_t *device) {
    if (device != NULL && report->source == FISCAL_SOURCE_ZSUM && device->mirror == FISCAL_MIRROR_POS) {
        return FISCAL_REJECT_BAD_FIELD;
    }
    return device == NULL ? FISCAL_REJECT_UNKNOWN : FISCAL_VALID;
}

static uint8_t report_problem(const fiscal_slice_t *slice, const monthend_slice_t *monthend,
                              const fiscal_report_t *report) {
    uint8_t problem = fiscal_report_field_problem(report);
    if (problem == FISCAL_VALID) problem = device_field_problem(report, fiscal_device(slice, report->device));
    if (problem == FISCAL_VALID) problem = fiscal_report_range_problem(report);
    if (problem != FISCAL_VALID) return problem;
    if (!fiscal_active(slice, report->device, report->month_day)) return FISCAL_REJECT_NOT_ACTIVE;
    if (monthend_month_closed(monthend, report->month_day)) return FISCAL_REJECT_CLOSED;
    return FISCAL_VALID;
}

static void refuse_report(rx_emit_t *out, const ev_t *command, const fiscal_report_t *report, uint8_t reason) {
    fiscal_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.month_day = report->month_day;
    rejected.device = report->device;
    rejected.kind = report->kind;
    rejected.source = report->source;
    rejected.reason = reason;
    fiscal_refuse(out, command, &rejected);
}

static bool person_decided(const fiscal_report_t *held, const fiscal_report_t *report) {
    return (held->flags & FISCAL_FLAG_CHECKED) != 0 && (report->flags & FISCAL_FLAG_CHECKED) == 0;
}

static uint8_t held_problem(const fiscal_slice_t *slice, const fiscal_report_t *held, const fiscal_report_t *report) {
    if (held != NULL && person_decided(held, report)) return FISCAL_REJECT_PERSON_DECIDED;
    if (held == NULL && fiscal_reports_used(slice) >= FISCAL_REPORTS_CAP) return FISCAL_REJECT_FULL;
    return FISCAL_VALID;
}

void fiscal_react_report(const fiscal_slice_t *slice, const monthend_slice_t *monthend, const ev_t *command,
                         rx_emit_t *out) {
    fiscal_report_t report;
    const fiscal_report_t *held;
    uint8_t problem;
    if (!ev_get(command, fiscal_row(FISCAL_PUT_REPORT), &report, sizeof report)) return;
    problem = report_problem(slice, monthend, &report);
    if (problem != FISCAL_VALID) {
        refuse_report(out, command, &report, problem);
        return;
    }
    held = fiscal_report(slice, report.device, report.kind, report.month_day, report.currency, report.source);
    if (held != NULL && memcmp(held, &report, sizeof report) == 0) return;
    problem = held_problem(slice, held, &report);
    if (problem != FISCAL_VALID) {
        refuse_report(out, command, &report, problem);
        return;
    }
    fiscal_emit(out, command, FISCAL_REPORT_SET, &report, sizeof report);
}
