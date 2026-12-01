#include "systems/club/books/closetool/src/closetool_internal.h"

static const char *const fiscal_args[] = {"month"};
static const char *const group_letters[FISCAL_RATES] = {"A", "B", "V", "G"};

static const fiscal_report_t *shown_report(const closetool_run_t *run, uint8_t device, uint8_t kind, int32_t month) {
    static const uint8_t sources[] = {FISCAL_SOURCE_ZSUM, FISCAL_SOURCE_PRINTED};
    static const uint16_t currencies[] = {CLOSETOOL_EUR, CLOSETOOL_BGN};
    size_t source, currency;
    for (source = 0; source < sizeof sources / sizeof sources[0]; source++) {
        for (currency = 0; currency < sizeof currencies / sizeof currencies[0]; currency++) {
            const fiscal_report_t *report =
                fiscal_report(run->fiscal, device, kind, month, currencies[currency], sources[source]);
            if (report != NULL) return report;
        }
    }
    return NULL;
}

static void put_payments(core_buf_t *text, const fiscal_report_t *report) {
    static const char *const names[FISCAL_AMOUNTS] = {"cash ", ", card ", ", other ", ", total ", ", storno "};
    size_t index;
    closetool_put(text, "    payments: ");
    for (index = 0; index < FISCAL_AMOUNTS; index++) {
        closetool_put(text, names[index]);
        closetool_put_amount(text, report->amounts[index]);
    }
    core_buf_put_char(text, '\n');
}

static void put_vat(core_buf_t *text, const fiscal_report_t *report) {
    size_t index;
    closetool_put(text, "    vat: ");
    for (index = 0; index < FISCAL_RATES; index++) {
        closetool_put(text, group_letters[index]);
        core_buf_put_char(text, ' ');
        closetool_put_amount(text, report->amounts[index]);
        closetool_put(text, " at ");
        closetool_put_rate(text, report->rates[index]);
        closetool_put(text, " %, ");
    }
    closetool_put(text, "VAT ");
    closetool_put_amount(text, report->amounts[FISCAL_VAT_TOTAL]);
    core_buf_put_char(text, '\n');
}

static uint8_t largest_at(const int64_t *values, size_t count, int64_t *largest) {
    uint8_t found = FISCAL_AMOUNTS, index;
    for (index = 0; index < count; index++) {
        if (closetool_magnitude(values[index]) <= closetool_magnitude(*largest)) continue;
        *largest = values[index];
        found = index;
    }
    return found;
}

static void put_printed_verdict(core_buf_t *text, const fiscal_device_check_t *check) {
    int64_t largest = 0;
    uint8_t payments_at, vat_at;
    closetool_put(text, "; printed: ");
    if ((check->held & (FISCAL_HELD_PAYMENTS_PRINTED | FISCAL_HELD_VAT_PRINTED)) == 0) {
        closetool_put(text, "none");
        return;
    }
    if (check->printed_agrees) {
        closetool_put(text, "agrees");
        return;
    }
    payments_at = largest_at(check->payments_difference, FISCAL_AMOUNTS, &largest);
    vat_at = largest_at(check->vat_difference, FISCAL_AMOUNTS, &largest);
    closetool_put(text, "differs by ");
    closetool_put_amount(text, largest);
    closetool_put(text, " on ");
    if (vat_at < FISCAL_AMOUNTS) {
        closetool_put(text, closetool_figure_word(FISCAL_REPORT_VAT, vat_at));
    } else {
        closetool_put(text, closetool_figure_word(FISCAL_REPORT_PAYMENTS, payments_at));
    }
}

static bool differs(const int64_t *values) {
    size_t index;
    for (index = 0; index < FISCAL_AMOUNTS; index++) {
        if (closetool_magnitude(values[index]) > FISCAL_TOLERANCE_CENTS) return true;
    }
    return false;
}

static void problem(core_buf_t *text, bool *any, const char *words) {
    closetool_put(text, *any ? "; " : "    ");
    closetool_put(text, words);
    *any = true;
}

static void put_outside_problems(core_buf_t *text, const fiscal_device_check_t *check) {
    bool any = false;
    if (check->z_gap) {
        problem(text, &any, "Z gap: previous month ended at ");
        core_buf_put_u64(text, check->previous_last_z);
    }
    if ((check->held & FISCAL_HELD_PAYMENTS_ZSUM) == 0) problem(text, &any, "missing: payments Z sum");
    if ((check->held & FISCAL_HELD_VAT_ZSUM) == 0) problem(text, &any, "missing: vat Z sum");
    if ((check->held & (FISCAL_HELD_VAT_ZSUM | FISCAL_HELD_VAT_PRINTED)) != 0 && !check->vat_ok) {
        problem(text, &any, "the groups' VAT does not add up");
    }
    if ((check->held & FISCAL_HELD_PAYMENTS_PRINTED) != 0 && differs(check->payments_difference)) {
        problem(text, &any, "printed payments differs from the Z sum");
    }
    if ((check->held & FISCAL_HELD_VAT_PRINTED) != 0 && differs(check->vat_difference)) {
        problem(text, &any, "printed vat differs from the Z sum");
    }
    closetool_put_line(text, any ? "" : "    ok");
}

void closetool_put_outside_device(core_buf_t *text, closetool_run_t *run, uint8_t device, int32_t month) {
    fiscal_device_check_t *check = &run->ctx->device_checks[device - 1u];
    const fiscal_device_t *record = fiscal_device(run->fiscal, device);
    const fiscal_report_t *payments = shown_report(run, device, FISCAL_REPORT_PAYMENTS, month);
    const fiscal_report_t *vat = shown_report(run, device, FISCAL_REPORT_VAT, month);
    bool checked = fiscal_device_check(run->fiscal, device, month, check);
    closetool_put(text, "  ");
    closetool_put_device_label(text, run, device);
    closetool_put(text, " (");
    closetool_put(text, closetool_vendor_word(record->vendor));
    closetool_put(text, ", not mirrored): ");
    closetool_put_both_held(text, run, device, month);
    if (checked) put_printed_verdict(text, check);
    closetool_put_line(text, ".");
    if (payments != NULL) put_payments(text, payments);
    if (vat != NULL) put_vat(text, vat);
    if (checked) put_outside_problems(text, check);
}

static bool month_ok(closetool_run_t *run, int32_t month, bool *any_in_use) {
    uint8_t register_kind;
    bool all_ok = true;
    *any_in_use = false;
    for (register_kind = SALES_REG_DOOR; register_kind <= SALES_REG_OTHER; register_kind++) {
        if (!closetool_register_in_use(run, register_kind, month)) continue;
        *any_in_use = true;
        if (!fiscal_compare(run->fiscal, run->sales, register_kind, month, &run->ctx->compare) || !run->ctx->compare.ok) {
            all_ok = false;
        }
    }
    return all_ok;
}

static void put_names(core_buf_t *text, uint8_t kind, uint8_t review) {
    uint8_t index;
    const char *separator = ": ";
    for (index = 0; index < FISCAL_AMOUNTS; index++) {
        if ((review & (1u << index)) == 0) continue;
        closetool_put(text, separator);
        closetool_put(text, closetool_figure_word(kind, index));
        separator = ", ";
    }
}

static void put_waiting(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    const char *separator = "Figures waiting for a person's check: ";
    uint32_t position;
    for (position = 0; position < run->fiscal->n_reports && position < FISCAL_REPORTS_CAP; position++) {
        const fiscal_report_t *report = &run->fiscal->reports[position];
        if (report->month_day != month || report->review == 0 || (report->flags & FISCAL_FLAG_CHECKED) != 0) continue;
        closetool_put(text, separator);
        separator = "; ";
        closetool_put_device_label(text, run, report->device);
        core_buf_put_char(text, ' ');
        closetool_put(text, closetool_kind_word(report->kind));
        put_names(text, report->kind, report->review);
    }
    closetool_put_line(text, separator[0] == ';' ? "." : "No figures wait for a check.");
}

bool closetool_fiscal_month(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    int32_t month = 0;
    bool any_in_use = false, all_ok;
    uint8_t register_kind;
    if (!closetool_args_known(args, fiscal_args, sizeof fiscal_args / sizeof fiscal_args[0], text)) return false;
    if (!closetool_month_needed(run, args, false, &month, text)) return false;
    if (run->fiscal == NULL) return !closetool_fail(text, "Not available: fiscal.");
    all_ok = month_ok(run, month, &any_in_use);
    closetool_put(text, "Fiscal reports ");
    closetool_put_month(text, month);
    if (!any_in_use) {
        closetool_put_line(text, ": no fiscal device was in use.");
        return true;
    }
    closetool_put_line(text, all_ok ? ": ok." : ": not ok.");
    closetool_put_line(text, "The VAT split from receipts assumes the tip line is the only group A item.");
    for (register_kind = SALES_REG_DOOR; register_kind <= SALES_REG_OTHER; register_kind++) {
        if (closetool_register_in_use(run, register_kind, month)) {
            closetool_put_register_block(text, run, register_kind, month);
        }
    }
    put_waiting(text, run, month);
    return true;
}
