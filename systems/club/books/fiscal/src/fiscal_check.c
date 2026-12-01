#include <string.h>

#include "systems/club/books/fiscal/src/fiscal_internal.h"

enum { PAYMENTS = 0, VAT = 1, PRINTED = 0, ZSUM = 1 };

static void mark_held(const fiscal_held_t *held, fiscal_device_check_t *out) {
    unsigned kind, source;
    for (kind = 0; kind < FISCAL_KINDS; kind++) {
        for (source = 0; source < FISCAL_SOURCES; source++) {
            const fiscal_report_t *report = held->report[kind][source];
            uint8_t bit = fiscal_held_bit((uint8_t)(kind + FISCAL_REPORT_PAYMENTS),
                                          (uint8_t)(source + FISCAL_SOURCE_PRINTED));
            if (report != NULL) out->held |= bit;
            if (report != NULL && report->file != 0) out->files |= bit;
        }
    }
}

static bool vat_reports_ok(const fiscal_held_t *held) {
    const fiscal_report_t *printed = held->report[VAT][PRINTED];
    const fiscal_report_t *zsum = held->report[VAT][ZSUM];
    if (printed == NULL && zsum == NULL) return false;
    return (printed == NULL || fiscal_vat_ok(printed)) && (zsum == NULL || fiscal_vat_ok(zsum));
}

static bool kind_agrees(const fiscal_report_t *printed, const fiscal_report_t *zsum, int64_t difference[]) {
    bool agrees;
    size_t index;
    if (printed == NULL) return true;
    if (zsum == NULL) return false;
    agrees = printed->currency == zsum->currency;
    for (index = 0; index < FISCAL_AMOUNTS; index++) {
        difference[index] = printed->amounts[index] - zsum->amounts[index];
        if (fiscal_magnitude(difference[index]) > FISCAL_TOLERANCE_CENTS) agrees = false;
    }
    return agrees;
}

static const fiscal_report_t *z_report(const fiscal_slice_t *fiscal, uint8_t device, int32_t month_day) {
    const fiscal_report_t *payments = fiscal_report_any(fiscal, device, FISCAL_REPORT_PAYMENTS, month_day,
                                                        FISCAL_SOURCE_ZSUM);
    const fiscal_report_t *vat = fiscal_report_any(fiscal, device, FISCAL_REPORT_VAT, month_day, FISCAL_SOURCE_ZSUM);
    if (payments != NULL && payments->z_count > 0) return payments;
    return vat != NULL && vat->z_count > 0 ? vat : NULL;
}

static const fiscal_report_t *earlier_z_report(const fiscal_slice_t *fiscal, uint8_t device, int32_t month_day) {
    fiscal_report_t key;
    uint32_t position;
    memset(&key, 0, sizeof key);
    key.month_day = month_day;
    for (position = fiscal_report_at(fiscal, &key); position > 0; position--) {
        const fiscal_report_t *report = &fiscal->reports[position - 1u];
        if (report->device == device && report->source == FISCAL_SOURCE_ZSUM && report->z_count > 0) {
            return z_report(fiscal, device, report->month_day);
        }
    }
    return NULL;
}

static void check_z(const fiscal_slice_t *fiscal, uint8_t device, int32_t month_day, fiscal_device_check_t *out) {
    const fiscal_report_t *current = z_report(fiscal, device, month_day);
    const fiscal_report_t *previous = earlier_z_report(fiscal, device, month_day);
    if (current != NULL) out->first_z = current->first_z;
    if (previous != NULL) out->previous_last_z = previous->last_z;
    if (current == NULL || previous == NULL) return;
    out->z_gap = (uint64_t)previous->last_z + 1u != current->first_z;
}

static void check_outside_mirror(const fiscal_slice_t *fiscal, const fiscal_held_t *held, int32_t month_day,
                                 fiscal_device_check_t *out) {
    bool payments_agree = kind_agrees(held->report[PAYMENTS][PRINTED], held->report[PAYMENTS][ZSUM],
                                      out->payments_difference);
    bool vat_agrees = kind_agrees(held->report[VAT][PRINTED], held->report[VAT][ZSUM], out->vat_difference);
    uint8_t both_sums = FISCAL_HELD_PAYMENTS_ZSUM | FISCAL_HELD_VAT_ZSUM;
    out->printed_agrees = payments_agree && vat_agrees;
    check_z(fiscal, out->device, month_day, out);
    out->ok = (out->held & both_sums) == both_sums && out->vat_ok && !out->z_gap && out->printed_agrees;
}

static void check_mirrored(fiscal_device_check_t *out) {
    uint8_t both_printed = FISCAL_HELD_PAYMENTS_PRINTED | FISCAL_HELD_VAT_PRINTED;
    out->ok = (out->held & both_printed) == both_printed && (out->files & both_printed) == both_printed && out->vat_ok;
}

bool fiscal_device_check(const fiscal_slice_t *fiscal, uint8_t device, int32_t month_day, fiscal_device_check_t *out) {
    const fiscal_device_t *record = fiscal_device(fiscal, device);
    fiscal_held_t held;
    if (out != NULL) memset(out, 0, sizeof *out);
    if (record == NULL || out == NULL || !fiscal_month_ok(month_day)) return false;
    out->device = device;
    out->mirror = record->mirror;
    fiscal_hold(fiscal, device, month_day, &held);
    mark_held(&held, out);
    out->vat_ok = vat_reports_ok(&held);
    if (record->mirror == FISCAL_MIRROR_NONE) {
        check_outside_mirror(fiscal, &held, month_day, out);
    } else {
        check_mirrored(out);
    }
    return true;
}
