#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/src/fiscal_glue.h"

typedef struct fiscal_verdict {
    bool complete;
    bool rates_ok;
    bool outside_ok;
} fiscal_verdict;

static void add_amounts(int64_t sum[], const books_fiscal_report_set *report) {
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) sum[index] = fiscal_sum(sum[index], report->amounts[index]);
}

static void take_printed_vat(fiscal_compare *result, fiscal_verdict *verdict, const books_fiscal_report_set *report) {
    add_amounts(result->vat, report);
    result->has_vat = 1;
    if (!fiscal_vat_ok(report)) result->vat_ok = 0;
    if (report->rates[FISCAL_GROUP_B] != FISCAL_RATE_STANDARD) verdict->rates_ok = false;
    if ((report->flags & BOOKS_REPORT_OTHER_GROUPS) != 0) result->other_groups = 1;
}

static void take_printed(fiscal_compare *result, fiscal_verdict *verdict, const books_fiscal_report_set *report) {
    if (report->file == 0) result->files_ok = 0;
    if (report->kind == BOOKS_REPORT_VAT) {
        take_printed_vat(result, verdict, report);
        return;
    }
    add_amounts(result->payments, report);
    result->has_payments = 1;
}

static void take_mirrored(const fiscal_book *book, fiscal_key *key, fiscal_compare *result, fiscal_verdict *verdict) {
    result->pos_devices++;
    key->source = BOOKS_REPORT_PRINTED;
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        const books_fiscal_report_set *report;
        key->kind = kind;
        report = fiscal_report(book, key);
        if (report == NULL) {
            verdict->complete = false;
        } else {
            take_printed(result, verdict, report);
        }
    }
}

static void take_outside(const fiscal_book *book, fiscal_key *key, fiscal_compare *result, fiscal_verdict *verdict) {
    const books_fiscal_report_set *payments;
    const books_fiscal_report_set *vat;
    fiscal_device_check check;
    bool checked = fiscal_device_check_of(book, key->device, key->month_day, &check);
    result->none_devices++;
    key->source = BOOKS_REPORT_ZSUM;
    key->kind = BOOKS_REPORT_PAYMENTS;
    payments = fiscal_report(book, key);
    key->kind = BOOKS_REPORT_VAT;
    vat = fiscal_report(book, key);
    if (payments != NULL) add_amounts(result->zsum_payments, payments);
    if (vat != NULL) add_amounts(result->zsum_vat, vat);
    if (vat != NULL && (vat->flags & BOOKS_REPORT_OTHER_GROUPS) != 0) result->other_groups = 1;
    if (!checked || !check.in_order) verdict->outside_ok = false;
}

static void receipt_payments(const fiscal_expected *expected, int64_t figures[]) {
    figures[FISCAL_PAY_CASH] = expected->cash_cents;
    figures[FISCAL_PAY_CARD] = expected->card_cents;
    figures[FISCAL_PAY_OTHER] = expected->other_cents;
    figures[FISCAL_PAY_TOTAL] = expected->total_cents;
    figures[FISCAL_PAY_STORNO] = expected->refund_cents;
}

static bool within_tolerance(const int64_t difference[], size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (fiscal_magnitude(difference[index]) > FISCAL_TOLERANCE_CENTS) return false;
    }
    return true;
}

static bool differences_within(fiscal_compare *result) {
    int64_t expected[BOOKS_AMOUNTS];
    receipt_payments(&result->expected, expected);
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) {
        result->payments_difference[index] = fiscal_difference(result->payments[index], expected[index]);
    }
    for (size_t index = 0; index < BOOKS_RATES; index++) {
        result->vat_difference[index] = fiscal_difference(result->vat[index], result->expected.turnover_cents[index]);
    }
    return within_tolerance(result->payments_difference, BOOKS_AMOUNTS) &&
           within_tolerance(result->vat_difference, BOOKS_RATES);
}

static bool mirrored_ok(fiscal_compare *result, const fiscal_verdict *verdict) {
    bool within = differences_within(result);
    if (result->pos_devices == 0) return true;
    return verdict->complete && verdict->rates_ok && result->files_ok && result->vat_ok && within;
}

static void take_devices(const fiscal_book *book, int32_t month_day, fiscal_compare *result, fiscal_verdict *verdict) {
    uint32_t used = fiscal_devices_used(book);
    for (uint32_t position = 0; position < used; position++) {
        const books_fiscal_device_set *record = &book->devices[position];
        fiscal_key key = {.month_day = month_day, .currency = FISCAL_EURO, .device = (uint8_t)(position + 1u)};
        if (record->register_kind != result->register_kind || !fiscal_active(book, key.device, month_day)) continue;
        if (record->mirror == BOOKS_MIRROR_POS) {
            take_mirrored(book, &key, result, verdict);
        } else {
            take_outside(book, &key, result, verdict);
        }
    }
}

bool fiscal_register_ok(uint8_t register_kind) {
    return register_kind >= BOOKS_REGISTER_DOOR && register_kind <= BOOKS_REGISTER_OTHER;
}

bool fiscal_receipts_of(const money_sales_shared_sales *sales, const fiscal_month *month, fiscal_expected *expected) {
    memset(expected, 0, sizeof *expected);
    if (month->register_kind == BOOKS_REGISTER_OTHER) return true;
    return fiscal_expected_of(sales, month->register_kind, month->month_day, expected);
}

bool fiscal_compare_of(const fiscal_book *book, const money_sales_shared_sales *sales, const fiscal_month *month,
                       fiscal_compare *result) {
    fiscal_verdict verdict = {true, true, true};
    if (result != NULL) memset(result, 0, sizeof *result);
    if (book == NULL || sales == NULL || month == NULL || result == NULL) return false;
    if (!fiscal_register_ok(month->register_kind) || !fiscal_month_ok(month->month_day)) return false;
    if (!fiscal_receipts_of(sales, month, &result->expected)) return false;
    result->register_kind = month->register_kind;
    result->files_ok = 1;
    result->vat_ok = 1;
    take_devices(book, month->month_day, result, &verdict);
    result->in_order = mirrored_ok(result, &verdict) && verdict.outside_ok;
    return true;
}
