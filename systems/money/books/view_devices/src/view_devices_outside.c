#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_devices/src/view_devices_glue.h"

static const books_fiscal_report_set *view_devices_shown_report(const fiscal_book *book, uint8_t device, uint8_t kind,
                                                                int32_t month) {
    static const uint8_t sources[] = {BOOKS_REPORT_ZSUM, BOOKS_REPORT_PRINTED};
    static const uint16_t currencies[] = {VIEW_DEVICES_CURRENCY_EUR, VIEW_DEVICES_CURRENCY_BGN};
    for (size_t source = 0; source < sizeof sources / sizeof sources[0]; source++) {
        for (size_t currency = 0; currency < sizeof currencies / sizeof currencies[0]; currency++) {
            fiscal_key key = {.month_day = month, .currency = currencies[currency], .device = device, .kind = kind,
                              .source = sources[source]};
            const books_fiscal_report_set *report = fiscal_report(book, &key);
            if (report != NULL) return report;
        }
    }
    return NULL;
}

static void view_devices_put_payments(rows *builder, const books_fiscal_report_set *report) {
    static const char *const names[BOOKS_AMOUNTS] = {"cash ", ", card ", ", other ", ", total ", ", storno "};
    rows_literal(builder, "    payments: ");
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) {
        rows_literal(builder, names[index]);
        rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, report->amounts[index]);
    }
    rows_literal(builder, "\n");
}

static void view_devices_put_vat(rows *builder, const books_fiscal_report_set *report) {
    static const char *const letters[BOOKS_RATES] = {"A", "B", "V", "G"};
    rows_literal(builder, "    vat: ");
    for (size_t index = 0; index < BOOKS_RATES; index++) {
        rows_literal(builder, letters[index]);
        rows_literal(builder, " ");
        rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, report->amounts[index]);
        rows_literal(builder, " at ");
        view_devices_put_rate(builder, report->rates[index]);
        rows_literal(builder, " %, ");
    }
    rows_literal(builder, "VAT ");
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, report->amounts[FISCAL_VAT_TOTAL]);
    rows_literal(builder, "\n");
}

static uint8_t view_devices_largest_at(const int64_t *values, int64_t *largest) {
    uint8_t found = BOOKS_AMOUNTS;
    for (uint8_t index = 0; index < BOOKS_AMOUNTS; index++) {
        if (view_devices_magnitude(values[index]) <= view_devices_magnitude(*largest)) continue;
        *largest = values[index];
        found = index;
    }
    return found;
}

static void view_devices_put_differs(rows *builder, const fiscal_device_check *check);

static void view_devices_put_printed_verdict(rows *builder, const fiscal_device_check *check) {
    rows_literal(builder, "; printed: ");
    if ((check->held & (FISCAL_HELD_PAYMENTS_PRINTED | FISCAL_HELD_VAT_PRINTED)) == 0u) {
        rows_literal(builder, "none");
        return;
    }
    if (check->printed_agrees != 0u) {
        rows_literal(builder, "agrees");
        return;
    }
    view_devices_put_differs(builder, check);
}

static void view_devices_put_differs(rows *builder, const fiscal_device_check *check) {
    int64_t largest = 0;
    uint8_t payments_at = view_devices_largest_at(check->payments_difference, &largest);
    uint8_t vat_at = view_devices_largest_at(check->vat_difference, &largest);
    rows_literal(builder, "differs by ");
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, largest);
    rows_literal(builder, " on ");
    if (vat_at < BOOKS_AMOUNTS) {
        rows_literal(builder, view_devices_figure_word(BOOKS_REPORT_VAT, vat_at));
    } else {
        rows_literal(builder, view_devices_figure_word(BOOKS_REPORT_PAYMENTS, payments_at));
    }
}

static bool view_devices_differs(const int64_t *values) {
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) {
        if (view_devices_magnitude(values[index]) > FISCAL_TOLERANCE_CENTS) return true;
    }
    return false;
}

static void view_devices_problem_words(view_devices_problems *problems, const char *words) {
    view_devices_problem(problems, "    ", "; ");
    rows_literal(problems->builder, words);
}

static void view_devices_put_zsum_problems(view_devices_problems *problems, const fiscal_device_check *check) {
    if (check->z_gap != 0u) {
        view_devices_problem_words(problems, "Z gap: previous month ended at ");
        rows_unsigned(problems->builder, VIEW_DEVICES_KEY_NUMBER, check->previous_last_z);
    }
    if ((check->held & FISCAL_HELD_PAYMENTS_ZSUM) == 0u) view_devices_problem_words(problems, "missing: payments Z sum");
    if ((check->held & FISCAL_HELD_VAT_ZSUM) == 0u) view_devices_problem_words(problems, "missing: vat Z sum");
}

static void view_devices_put_outside_problems(rows *builder, const fiscal_device_check *check) {
    view_devices_problems problems = {.builder = builder};
    view_devices_put_zsum_problems(&problems, check);
    if ((check->held & (FISCAL_HELD_VAT_ZSUM | FISCAL_HELD_VAT_PRINTED)) != 0u && check->vat_ok == 0u) {
        view_devices_problem_words(&problems, "the groups' VAT does not add up");
    }
    if ((check->held & FISCAL_HELD_PAYMENTS_PRINTED) != 0u && view_devices_differs(check->payments_difference)) {
        view_devices_problem_words(&problems, "printed payments differs from the Z sum");
    }
    if ((check->held & FISCAL_HELD_VAT_PRINTED) != 0u && view_devices_differs(check->vat_difference)) {
        view_devices_problem_words(&problems, "printed vat differs from the Z sum");
    }
    rows_literal(builder, problems.any ? "\n" : "    ok\n");
}

static void view_devices_put_outside_head(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month) {
    const books_fiscal_device_set *record = fiscal_device(reads->fiscal, device);
    rows_literal(builder, "  ");
    view_devices_put_label(builder, reads->fiscal, device);
    rows_literal(builder, " (");
    rows_literal(builder, view_devices_vendor_word(record->vendor));
    rows_literal(builder, ", not mirrored): ");
    view_devices_put_both_held(builder, reads, device, month);
}

void view_devices_put_outside_device(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month) {
    const fiscal_book *book = reads->fiscal;
    const books_fiscal_report_set *payments = view_devices_shown_report(book, device, BOOKS_REPORT_PAYMENTS, month);
    const books_fiscal_report_set *vat = view_devices_shown_report(book, device, BOOKS_REPORT_VAT, month);
    fiscal_device_check check;
    bool checked = fiscal_device_check_of(book, device, month, &check);
    view_devices_put_outside_head(builder, reads, device, month);
    if (checked) view_devices_put_printed_verdict(builder, &check);
    rows_literal(builder, ".\n");
    if (payments != NULL) view_devices_put_payments(builder, payments);
    if (vat != NULL) view_devices_put_vat(builder, vat);
    if (checked) view_devices_put_outside_problems(builder, &check);
}
