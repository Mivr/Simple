#include <string.h>

#include "systems/club/books/fiscal/src/fiscal_internal.h"

typedef struct {
    bool complete;
    bool rates_ok;
    bool outside_ok;
} fiscal_verdict_t;

static void add_amounts(int64_t sum[], const fiscal_report_t *report) {
    size_t index;
    for (index = 0; index < FISCAL_AMOUNTS; index++) sum[index] += report->amounts[index];
}

static bool register_ok(uint8_t register_kind) {
    return register_kind >= SALES_REG_DOOR && register_kind <= SALES_REG_OTHER;
}

static bool receipts_of(const sales_slice_t *sales, uint8_t register_kind, int32_t month_day,
                        fiscal_expected_t *expected) {
    memset(expected, 0, sizeof *expected);
    if (register_kind == SALES_REG_OTHER) return true;
    return fiscal_expected(sales, register_kind, month_day, expected);
}

static void take_printed_vat(fiscal_compare_t *out, fiscal_verdict_t *verdict, const fiscal_report_t *report) {
    add_amounts(out->vat, report);
    out->has_vat = 1;
    if (!fiscal_vat_ok(report)) out->vat_ok = 0;
    if (report->rates[FISCAL_GROUP_B] != FISCAL_RATE_STANDARD) verdict->rates_ok = false;
    if ((report->flags & FISCAL_FLAG_OTHER_GROUPS) != 0) out->other_groups = 1;
}

static void take_printed(fiscal_compare_t *out, fiscal_verdict_t *verdict, const fiscal_report_t *report) {
    if (report->file == 0) out->files_ok = 0;
    if (report->kind == FISCAL_REPORT_VAT) {
        take_printed_vat(out, verdict, report);
        return;
    }
    add_amounts(out->payments, report);
    out->has_payments = 1;
}

static void take_mirrored(const fiscal_slice_t *fiscal, uint8_t device, int32_t month_day, fiscal_compare_t *out,
                          fiscal_verdict_t *verdict) {
    uint8_t kind;
    out->pos_devices++;
    for (kind = FISCAL_REPORT_PAYMENTS; kind <= FISCAL_REPORT_VAT; kind++) {
        const fiscal_report_t *report =
            fiscal_report(fiscal, device, kind, month_day, FISCAL_EURO, FISCAL_SOURCE_PRINTED);
        if (report == NULL) {
            verdict->complete = false;
        } else {
            take_printed(out, verdict, report);
        }
    }
}

static void take_outside(const fiscal_slice_t *fiscal, uint8_t device, int32_t month_day, fiscal_compare_t *out,
                         fiscal_verdict_t *verdict) {
    const fiscal_report_t *payments = fiscal_report(fiscal, device, FISCAL_REPORT_PAYMENTS, month_day, FISCAL_EURO,
                                                    FISCAL_SOURCE_ZSUM);
    const fiscal_report_t *vat = fiscal_report(fiscal, device, FISCAL_REPORT_VAT, month_day, FISCAL_EURO,
                                               FISCAL_SOURCE_ZSUM);
    fiscal_device_check_t check;
    out->none_devices++;
    if (payments != NULL) add_amounts(out->zsum_payments, payments);
    if (vat != NULL) add_amounts(out->zsum_vat, vat);
    if (vat != NULL && (vat->flags & FISCAL_FLAG_OTHER_GROUPS) != 0) out->other_groups = 1;
    if (!fiscal_device_check(fiscal, device, month_day, &check) || !check.ok) verdict->outside_ok = false;
}

static void receipt_payments(const fiscal_expected_t *expected, int64_t figures[]) {
    figures[FISCAL_PAY_CASH] = expected->cash_cents;
    figures[FISCAL_PAY_CARD] = expected->card_cents;
    figures[FISCAL_PAY_OTHER] = expected->other_cents;
    figures[FISCAL_PAY_TOTAL] = expected->total_cents;
    figures[FISCAL_PAY_STORNO] = expected->refund_cents;
}

static bool within_tolerance(const int64_t difference[], size_t count) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (fiscal_magnitude(difference[index]) > FISCAL_TOLERANCE_CENTS) return false;
    }
    return true;
}

static bool differences_within(fiscal_compare_t *out) {
    int64_t expected[FISCAL_AMOUNTS];
    size_t index;
    receipt_payments(&out->expected, expected);
    for (index = 0; index < FISCAL_AMOUNTS; index++) {
        out->payments_difference[index] = out->payments[index] - expected[index];
    }
    for (index = 0; index < FISCAL_RATES; index++) {
        out->vat_difference[index] = out->vat[index] - out->expected.turnover_cents[index];
    }
    return within_tolerance(out->payments_difference, FISCAL_AMOUNTS) &&
           within_tolerance(out->vat_difference, FISCAL_RATES);
}

static bool mirrored_ok(fiscal_compare_t *out, const fiscal_verdict_t *verdict) {
    bool within = differences_within(out);
    if (out->pos_devices == 0) return true;
    return verdict->complete && verdict->rates_ok && out->files_ok && out->vat_ok && within;
}

static void take_devices(const fiscal_slice_t *fiscal, int32_t month_day, fiscal_compare_t *out,
                         fiscal_verdict_t *verdict) {
    uint32_t used = fiscal_devices_used(fiscal), position;
    for (position = 0; position < used; position++) {
        const fiscal_device_t *record = &fiscal->devices[position];
        uint8_t device = (uint8_t)(position + 1u);
        if (record->register_kind != out->register_kind || !fiscal_active(fiscal, device, month_day)) continue;
        if (record->mirror == FISCAL_MIRROR_POS) {
            take_mirrored(fiscal, device, month_day, out, verdict);
        } else {
            take_outside(fiscal, device, month_day, out, verdict);
        }
    }
}

bool fiscal_compare(const fiscal_slice_t *fiscal, const sales_slice_t *sales, uint8_t register_kind, int32_t month_day,
                    fiscal_compare_t *out) {
    fiscal_verdict_t verdict = {true, true, true};
    if (out != NULL) memset(out, 0, sizeof *out);
    if (fiscal == NULL || sales == NULL || out == NULL || !register_ok(register_kind) || !fiscal_month_ok(month_day)) {
        return false;
    }
    if (!receipts_of(sales, register_kind, month_day, &out->expected)) return false;
    out->register_kind = register_kind;
    out->files_ok = 1;
    out->vat_ok = 1;
    take_devices(fiscal, month_day, out, &verdict);
    out->ok = mirrored_ok(out, &verdict) && verdict.outside_ok;
    return true;
}

typedef struct {
    int64_t sums[FISCAL_KINDS][FISCAL_AMOUNTS];
    bool complete[FISCAL_KINDS];
    unsigned devices;
} fiscal_mirrored_t;

static int64_t *figures_of(fiscal_register_month_t *out, unsigned kind_index) {
    return kind_index == 0 ? out->payments : out->vat;
}

static void month_device(const fiscal_slice_t *fiscal, uint8_t device, int32_t month_day, fiscal_register_month_t *out,
                         fiscal_mirrored_t *mirrored) {
    bool is_mirrored = fiscal_device(fiscal, device)->mirror == FISCAL_MIRROR_POS;
    unsigned kind_index;
    if (is_mirrored) mirrored->devices++;
    for (kind_index = 0; kind_index < FISCAL_KINDS; kind_index++) {
        uint8_t kind = (uint8_t)(kind_index + FISCAL_REPORT_PAYMENTS);
        const fiscal_report_t *printed =
            fiscal_report(fiscal, device, kind, month_day, FISCAL_EURO, FISCAL_SOURCE_PRINTED);
        const fiscal_report_t *zsum = fiscal_report(fiscal, device, kind, month_day, FISCAL_EURO, FISCAL_SOURCE_ZSUM);
        if (is_mirrored && printed == NULL) mirrored->complete[kind_index] = false;
        if (is_mirrored && printed != NULL) add_amounts(mirrored->sums[kind_index], printed);
        if (!is_mirrored && (zsum != NULL || printed != NULL)) {
            add_amounts(figures_of(out, kind_index), zsum != NULL ? zsum : printed);
        }
    }
}

static void receipt_vat(const fiscal_expected_t *expected, int64_t figures[]) {
    figures[FISCAL_GROUP_A] = expected->turnover_cents[FISCAL_GROUP_A];
    figures[FISCAL_GROUP_B] = expected->turnover_cents[FISCAL_GROUP_B];
    figures[FISCAL_GROUP_V] = 0;
    figures[FISCAL_GROUP_G] = 0;
    figures[FISCAL_VAT_TOTAL] = fiscal_group_vat(expected->turnover_cents[FISCAL_GROUP_B], FISCAL_RATE_STANDARD);
}

static bool receipts_seen(const fiscal_expected_t *expected) {
    return expected->cash_cents != 0 || expected->card_cents != 0 || expected->other_cents != 0 ||
           expected->refund_cents != 0;
}

static void add_figures(int64_t sum[], const int64_t figures[]) {
    size_t index;
    for (index = 0; index < FISCAL_AMOUNTS; index++) sum[index] += figures[index];
}

static void settle_mirrored(const fiscal_expected_t *expected, const fiscal_mirrored_t *mirrored,
                            fiscal_register_month_t *out) {
    unsigned kind_index;
    for (kind_index = 0; kind_index < FISCAL_KINDS; kind_index++) {
        int64_t receipts[FISCAL_AMOUNTS];
        bool use_receipts =
            mirrored->devices > 0 ? !mirrored->complete[kind_index] : out->devices == 0 && receipts_seen(expected);
        if (!use_receipts) {
            add_figures(figures_of(out, kind_index), mirrored->sums[kind_index]);
            continue;
        }
        if (kind_index == 0) receipt_payments(expected, receipts);
        if (kind_index == 1) receipt_vat(expected, receipts);
        add_figures(figures_of(out, kind_index), receipts);
        out->from_receipts = 1;
    }
}

bool fiscal_register_month(const fiscal_slice_t *fiscal, const sales_slice_t *sales, uint8_t register_kind,
                           int32_t month_day, fiscal_register_month_t *out) {
    fiscal_mirrored_t mirrored;
    fiscal_expected_t expected;
    uint32_t position;
    if (out != NULL) memset(out, 0, sizeof *out);
    if (fiscal == NULL || sales == NULL || out == NULL || !register_ok(register_kind) || !fiscal_month_ok(month_day)) {
        return false;
    }
    if (!receipts_of(sales, register_kind, month_day, &expected)) return false;
    memset(&mirrored, 0, sizeof mirrored);
    mirrored.complete[0] = true;
    mirrored.complete[1] = true;
    out->register_kind = register_kind;
    for (position = 0; position < fiscal_devices_used(fiscal); position++) {
        uint8_t device = (uint8_t)(position + 1u);
        if (fiscal->devices[position].register_kind != register_kind) continue;
        if (!fiscal_active(fiscal, device, month_day)) continue;
        out->devices++;
        month_device(fiscal, device, month_day, out, &mirrored);
    }
    settle_mirrored(&expected, &mirrored, out);
    return true;
}
