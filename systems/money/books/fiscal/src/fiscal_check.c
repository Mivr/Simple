#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/src/fiscal_glue.h"

enum { PAYMENTS = 0, VAT = 1, PRINTED = 0, ZSUM = 1 };

static void mark_held(const fiscal_held *held, fiscal_device_check *result) {
    for (unsigned kind = 0; kind < FISCAL_KINDS; kind++) {
        for (unsigned source = 0; source < FISCAL_SOURCES; source++) {
            const books_fiscal_report_set *report = held->report[kind][source];
            uint8_t bit = fiscal_held_bit((uint8_t)(kind + BOOKS_REPORT_PAYMENTS),
                                          (uint8_t)(source + BOOKS_REPORT_PRINTED));
            if (report != NULL) result->held |= bit;
            if (report != NULL && report->file != 0) result->files |= bit;
        }
    }
}

static bool vat_reports_ok(const fiscal_held *held) {
    const books_fiscal_report_set *printed = held->report[VAT][PRINTED];
    const books_fiscal_report_set *zsum = held->report[VAT][ZSUM];
    if (printed == NULL && zsum == NULL) return false;
    return (printed == NULL || fiscal_vat_ok(printed)) && (zsum == NULL || fiscal_vat_ok(zsum));
}

static bool kind_agrees(const books_fiscal_report_set *printed, const books_fiscal_report_set *zsum,
                        int64_t difference[]) {
    bool agrees;
    if (printed == NULL) return true;
    if (zsum == NULL) return false;
    agrees = printed->currency == zsum->currency;
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) {
        difference[index] = fiscal_difference(printed->amounts[index], zsum->amounts[index]);
        if (fiscal_magnitude(difference[index]) > FISCAL_TOLERANCE_CENTS) agrees = false;
    }
    return agrees;
}

static const books_fiscal_report_set *z_report(const fiscal_book *book, uint8_t device, int32_t month_day) {
    fiscal_key key = {.month_day = month_day, .device = device, .kind = BOOKS_REPORT_PAYMENTS,
                      .source = BOOKS_REPORT_ZSUM};
    const books_fiscal_report_set *payments = fiscal_report_any(book, &key);
    const books_fiscal_report_set *vat;
    key.kind = BOOKS_REPORT_VAT;
    vat = fiscal_report_any(book, &key);
    if (payments != NULL && payments->z_count > 0) return payments;
    return vat != NULL && vat->z_count > 0 ? vat : NULL;
}

static const books_fiscal_report_set *earlier_z_report(const fiscal_book *book, uint8_t device, int32_t month_day) {
    books_fiscal_report_set key;
    memset(&key, 0, sizeof key);
    key.month_day = month_day;
    for (uint32_t position = fiscal_report_at(book, &key); position > 0; position--) {
        const books_fiscal_report_set *report = &book->reports[position - 1u];
        if (report->device == device && report->source == BOOKS_REPORT_ZSUM && report->z_count > 0) {
            return z_report(book, device, report->month_day);
        }
    }
    return NULL;
}

static void check_z(const fiscal_book *book, int32_t month_day, fiscal_device_check *result) {
    const books_fiscal_report_set *current = z_report(book, result->device, month_day);
    const books_fiscal_report_set *previous = earlier_z_report(book, result->device, month_day);
    if (current != NULL) result->first_z = current->first_z;
    if (previous != NULL) result->previous_last_z = previous->last_z;
    if (current == NULL || previous == NULL) return;
    result->z_gap = (uint64_t)previous->last_z + 1u != current->first_z;
}

static void check_outside_mirror(const fiscal_book *book, const fiscal_held *held, int32_t month_day,
                                 fiscal_device_check *result) {
    bool payments_agree = kind_agrees(held->report[PAYMENTS][PRINTED], held->report[PAYMENTS][ZSUM],
                                      result->payments_difference);
    bool vat_agrees = kind_agrees(held->report[VAT][PRINTED], held->report[VAT][ZSUM], result->vat_difference);
    uint8_t both_sums = FISCAL_HELD_PAYMENTS_ZSUM | FISCAL_HELD_VAT_ZSUM;
    bool sums_held = (result->held & both_sums) == both_sums;
    result->printed_agrees = payments_agree && vat_agrees;
    check_z(book, month_day, result);
    result->in_order = sums_held && result->vat_ok && !result->z_gap && result->printed_agrees;
}

static void check_mirrored(fiscal_device_check *result) {
    uint8_t both_printed = FISCAL_HELD_PAYMENTS_PRINTED | FISCAL_HELD_VAT_PRINTED;
    bool printed_held = (result->held & both_printed) == both_printed;
    result->in_order = printed_held && (result->files & both_printed) == both_printed && result->vat_ok;
}

bool fiscal_device_check_of(const fiscal_book *book, uint8_t device, int32_t month_day, fiscal_device_check *result) {
    const books_fiscal_device_set *record = fiscal_device(book, device);
    fiscal_held held;
    if (result != NULL) memset(result, 0, sizeof *result);
    if (record == NULL || result == NULL || !fiscal_month_ok(month_day)) return false;
    result->device = device;
    result->mirror = record->mirror;
    fiscal_hold(book, device, month_day, &held);
    mark_held(&held, result);
    result->vat_ok = vat_reports_ok(&held);
    if (record->mirror == BOOKS_MIRROR_NONE) {
        check_outside_mirror(book, &held, month_day, result);
    } else {
        check_mirrored(result);
    }
    return true;
}
