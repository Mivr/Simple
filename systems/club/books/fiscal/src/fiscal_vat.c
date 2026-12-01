#include <string.h>

#include "systems/club/books/fiscal/src/fiscal_internal.h"

int64_t fiscal_group_vat(int64_t turnover, uint16_t rate) {
    int64_t size = fiscal_magnitude(turnover);
    int64_t divisor = (int64_t)FISCAL_RATE_SCALE + rate;
    int64_t vat = (size * rate * 2 + divisor) / (2 * divisor);
    return turnover < 0 ? -vat : vat;
}

static bool vat_figures_in_range(const fiscal_report_t *report) {
    size_t index;
    for (index = 0; index < FISCAL_AMOUNTS; index++) {
        if (fiscal_magnitude(report->amounts[index]) > FISCAL_AMOUNT_MAX_CENTS) return false;
    }
    for (index = 0; index < FISCAL_RATES; index++) {
        if (report->rates[index] > FISCAL_RATE_MAX) return false;
    }
    return true;
}

bool fiscal_vat_ok(const fiscal_report_t *report) {
    int64_t groups_vat = 0;
    size_t group;
    if (report == NULL || report->kind != FISCAL_REPORT_VAT || !vat_figures_in_range(report)) return false;
    for (group = 0; group < FISCAL_RATES; group++) {
        groups_vat += fiscal_group_vat(report->amounts[group], report->rates[group]);
    }
    return fiscal_magnitude(groups_vat - report->amounts[FISCAL_VAT_TOTAL]) <= FISCAL_TOLERANCE_CENTS;
}

bool fiscal_expected(const sales_slice_t *sales, uint8_t register_kind, int32_t month_day, fiscal_expected_t *out) {
    sales_month_t month;
    if (out != NULL) memset(out, 0, sizeof *out);
    if (sales == NULL || out == NULL || !fiscal_month_ok(month_day)) return false;
    if (!sales_month_register(sales, register_kind, month_day, &month)) return false;
    out->cash_cents = month.cash_cents;
    out->card_cents = month.card_cents;
    out->other_cents = month.other_cents;
    out->total_cents = month.cash_cents + month.card_cents + month.other_cents;
    out->tip_cents = month.tip_cents;
    out->refund_cents = month.refund_cents;
    out->turnover_cents[FISCAL_GROUP_A] = month.tip_cents;
    out->turnover_cents[FISCAL_GROUP_B] = out->total_cents - month.tip_cents;
    out->nights = month.nights;
    return true;
}
