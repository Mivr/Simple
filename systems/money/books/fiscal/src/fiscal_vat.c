#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/src/fiscal_glue.h"

_Static_assert((int)BOOKS_REGISTER_DOOR == (int)MONEY_REG_DOOR && (int)BOOKS_REGISTER_BAR == (int)MONEY_REG_BAR,
               "a register kind is the sales register");

int64_t fiscal_group_vat(int64_t turnover, uint16_t rate) {
    int64_t size = fiscal_magnitude(turnover);
    int64_t divisor = (int64_t)FISCAL_RATE_SCALE + rate;
    int64_t vat = (size * rate * 2 + divisor) / (2 * divisor);
    return turnover < 0 ? -vat : vat;
}

static bool vat_figures_in_range(const books_fiscal_report_set *report) {
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) {
        if (fiscal_magnitude(report->amounts[index]) > FISCAL_AMOUNT_MAX_CENTS) return false;
    }
    for (size_t index = 0; index < BOOKS_RATES; index++) {
        if (report->rates[index] > BOOKS_RATE_MAX) return false;
    }
    return true;
}

bool fiscal_vat_ok(const books_fiscal_report_set *report) {
    int64_t groups_vat = 0;
    if (report == NULL || report->kind != BOOKS_REPORT_VAT || !vat_figures_in_range(report)) return false;
    for (size_t group = 0; group < BOOKS_RATES; group++) {
        groups_vat += fiscal_group_vat(report->amounts[group], report->rates[group]);
    }
    return fiscal_magnitude(groups_vat - report->amounts[FISCAL_VAT_TOTAL]) <= FISCAL_TOLERANCE_CENTS;
}

bool fiscal_expected_of(const money_sales_shared_sales *sales, uint8_t register_kind, int32_t month_day,
                        fiscal_expected *result) {
    money_sales_shared_month month;
    if (result != NULL) memset(result, 0, sizeof *result);
    if (sales == NULL || result == NULL || !fiscal_month_ok(month_day)) return false;
    if (!money_sales_shared_month_register(sales, register_kind, month_day, &month)) return false;
    result->cash_cents = month.cash_cents;
    result->card_cents = month.card_cents;
    result->other_cents = month.other_cents;
    result->total_cents = fiscal_sum(fiscal_sum(month.cash_cents, month.card_cents), month.other_cents);
    result->tip_cents = month.tip_cents;
    result->refund_cents = month.refund_cents;
    result->turnover_cents[FISCAL_GROUP_A] = month.tip_cents;
    result->turnover_cents[FISCAL_GROUP_B] = fiscal_difference(result->total_cents, month.tip_cents);
    result->nights = month.nights;
    return true;
}

static int64_t clamped_turnover(int64_t turnover) {
    if (turnover > FISCAL_AMOUNT_MAX_CENTS) return FISCAL_AMOUNT_MAX_CENTS;
    return turnover < -FISCAL_AMOUNT_MAX_CENTS ? -FISCAL_AMOUNT_MAX_CENTS : turnover;
}

static int64_t report_groups_vat(const books_fiscal_report_set *report) {
    int64_t groups_vat = 0;
    for (size_t group = 0; group < BOOKS_RATES; group++) {
        uint16_t rate = report->rates[group] > BOOKS_RATE_MAX ? (uint16_t)BOOKS_RATE_MAX : report->rates[group];
        groups_vat = fiscal_sum(groups_vat, fiscal_group_vat(clamped_turnover(report->amounts[group]), rate));
    }
    return groups_vat;
}

static bool mirrored_in_register(const fiscal_book *book, uint8_t device, const fiscal_month *month) {
    const books_fiscal_device_set *record = fiscal_device(book, device);
    if (record == NULL || record->register_kind != month->register_kind) return false;
    return record->mirror == BOOKS_MIRROR_POS && fiscal_active(book, device, month->month_day);
}

int64_t fiscal_register_groups_vat(const fiscal_book *book, const fiscal_month *month) {
    int64_t sum = 0;
    if (book == NULL || month == NULL || !fiscal_register_ok(month->register_kind) || !fiscal_month_ok(month->month_day)) {
        return 0;
    }
    for (uint32_t position = 0; position < fiscal_devices_used(book); position++) {
        fiscal_key key = {.month_day = month->month_day, .currency = FISCAL_EURO, .device = (uint8_t)(position + 1u),
                          .kind = BOOKS_REPORT_VAT, .source = BOOKS_REPORT_PRINTED};
        const books_fiscal_report_set *report = NULL;
        if (!mirrored_in_register(book, key.device, month)) continue;
        report = fiscal_report(book, &key);
        if (report != NULL) sum = fiscal_sum(sum, report_groups_vat(report));
    }
    return sum;
}
