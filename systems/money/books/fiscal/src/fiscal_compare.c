#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/src/fiscal_glue.h"

typedef struct {
    bool complete;
    bool rates_ok;
    bool outside_ok;
} fiscal_verdict;

static void add_amounts(int64_t sum[], const books_fiscal_report_set *report) {
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) sum[index] = fiscal_sum(sum[index], report->amounts[index]);
}

static void take_printed_vat(fiscal_compare *out, fiscal_verdict *verdict, const books_fiscal_report_set *report) {
    add_amounts(out->vat, report);
    out->has_vat = 1;
    if (!fiscal_vat_ok(report)) out->vat_ok = 0;
    if (report->rates[FISCAL_GROUP_B] != FISCAL_RATE_STANDARD) verdict->rates_ok = false;
    if ((report->flags & BOOKS_REPORT_OTHER_GROUPS) != 0) out->other_groups = 1;
}

static void take_printed(fiscal_compare *out, fiscal_verdict *verdict, const books_fiscal_report_set *report) {
    if (report->file == 0) out->files_ok = 0;
    if (report->kind == BOOKS_REPORT_VAT) {
        take_printed_vat(out, verdict, report);
        return;
    }
    add_amounts(out->payments, report);
    out->has_payments = 1;
}

static void take_mirrored(const fiscal_book *book, fiscal_key *key, fiscal_compare *out, fiscal_verdict *verdict) {
    out->pos_devices++;
    key->source = BOOKS_REPORT_PRINTED;
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        const books_fiscal_report_set *report;
        key->kind = kind;
        report = fiscal_report(book, key);
        if (report == NULL) {
            verdict->complete = false;
        } else {
            take_printed(out, verdict, report);
        }
    }
}

static void take_outside(const fiscal_book *book, fiscal_key *key, fiscal_compare *out, fiscal_verdict *verdict) {
    const books_fiscal_report_set *payments;
    const books_fiscal_report_set *vat;
    fiscal_device_check check;
    out->none_devices++;
    key->source = BOOKS_REPORT_ZSUM;
    key->kind = BOOKS_REPORT_PAYMENTS;
    payments = fiscal_report(book, key);
    key->kind = BOOKS_REPORT_VAT;
    vat = fiscal_report(book, key);
    if (payments != NULL) add_amounts(out->zsum_payments, payments);
    if (vat != NULL) add_amounts(out->zsum_vat, vat);
    if (vat != NULL && (vat->flags & BOOKS_REPORT_OTHER_GROUPS) != 0) out->other_groups = 1;
    if (!fiscal_device_check_of(book, key->device, key->month_day, &check) || !check.ok) verdict->outside_ok = false;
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

static bool differences_within(fiscal_compare *out) {
    int64_t expected[BOOKS_AMOUNTS];
    receipt_payments(&out->expected, expected);
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) {
        out->payments_difference[index] = fiscal_difference(out->payments[index], expected[index]);
    }
    for (size_t index = 0; index < BOOKS_RATES; index++) {
        out->vat_difference[index] = fiscal_difference(out->vat[index], out->expected.turnover_cents[index]);
    }
    return within_tolerance(out->payments_difference, BOOKS_AMOUNTS) &&
           within_tolerance(out->vat_difference, BOOKS_RATES);
}

static bool mirrored_ok(fiscal_compare *out, const fiscal_verdict *verdict) {
    bool within = differences_within(out);
    if (out->pos_devices == 0) return true;
    return verdict->complete && verdict->rates_ok && out->files_ok && out->vat_ok && within;
}

static void take_devices(const fiscal_book *book, int32_t month_day, fiscal_compare *out, fiscal_verdict *verdict) {
    uint32_t used = fiscal_devices_used(book);
    for (uint32_t position = 0; position < used; position++) {
        const books_fiscal_device_set *record = &book->devices[position];
        fiscal_key key = {.month_day = month_day, .currency = FISCAL_EURO, .device = (uint8_t)(position + 1u)};
        if (record->register_kind != out->register_kind || !fiscal_active(book, key.device, month_day)) continue;
        if (record->mirror == BOOKS_MIRROR_POS) {
            take_mirrored(book, &key, out, verdict);
        } else {
            take_outside(book, &key, out, verdict);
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
                       fiscal_compare *out) {
    fiscal_verdict verdict = {true, true, true};
    if (out != NULL) memset(out, 0, sizeof *out);
    if (book == NULL || sales == NULL || month == NULL || out == NULL) return false;
    if (!fiscal_register_ok(month->register_kind) || !fiscal_month_ok(month->month_day)) return false;
    if (!fiscal_receipts_of(sales, month, &out->expected)) return false;
    out->register_kind = month->register_kind;
    out->files_ok = 1;
    out->vat_ok = 1;
    take_devices(book, month->month_day, out, &verdict);
    out->ok = mirrored_ok(out, &verdict) && verdict.outside_ok;
    return true;
}
