#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_devices/src/view_devices_glue.h"

static bool view_devices_mirrored(const books_fiscal_device_set *record, uint8_t register_kind) {
    return record->register_kind == register_kind && record->mirror == BOOKS_MIRROR_POS;
}

bool view_devices_register_in_use(const fiscal_book *book, uint8_t register_kind, int32_t month) {
    const books_fiscal_device_set *record = NULL;
    for (uint8_t device = 1; (record = fiscal_device(book, device)) != NULL; device++) {
        if (record->register_kind == register_kind && fiscal_active(book, device, month)) return true;
    }
    return false;
}

static void view_devices_put_mirrored_line(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month) {
    const books_fiscal_device_set *record = fiscal_device(reads->fiscal, device);
    rows_literal(builder, "  ");
    view_devices_put_label(builder, reads->fiscal, device);
    rows_literal(builder, " (");
    rows_literal(builder, view_devices_vendor_word(record->vendor));
    rows_literal(builder, ", pos ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, record->pos_register);
    rows_literal(builder, "): ");
    view_devices_put_both_held(builder, reads, device, month);
    rows_literal(builder, ".\n");
}

static void view_devices_put_compared(rows *builder, const char *figure, const int64_t *three) {
    rows_literal(builder, "  ");
    rows_literal(builder, figure);
    rows_literal(builder, ": reports ");
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, three[0]);
    rows_literal(builder, ", receipts ");
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, three[1]);
    rows_literal(builder, ", difference ");
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, three[2]);
    rows_literal(builder, "\n");
}

static int64_t view_devices_expected_of(const fiscal_expected *expected, uint8_t kind, uint8_t index) {
    const int64_t payments[BOOKS_AMOUNTS] = {expected->cash_cents, expected->card_cents, expected->other_cents,
                                             expected->total_cents, expected->refund_cents};
    if (kind == BOOKS_REPORT_PAYMENTS) return payments[index];
    return index < BOOKS_RATES ? expected->turnover_cents[index] : 0;
}

static void view_devices_put_figures(rows *builder, const fiscal_compare *compare) {
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        bool payments = kind == BOOKS_REPORT_PAYMENTS;
        const int64_t *reports = payments ? compare->payments : compare->vat;
        const int64_t *difference = payments ? compare->payments_difference : compare->vat_difference;
        uint8_t count = payments ? BOOKS_AMOUNTS : BOOKS_RATES;
        for (uint8_t index = 0; index < count; index++) {
            int64_t three[3] = {reports[index], view_devices_expected_of(&compare->expected, kind, index), difference[index]};
            view_devices_put_compared(builder, view_devices_figure_word(kind, index), three);
        }
    }
}

static void view_devices_put_differences(view_devices_problems *problems, const fiscal_compare *compare) {
    bool listed = false;
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        bool payments = kind == BOOKS_REPORT_PAYMENTS;
        const int64_t *difference = payments ? compare->payments_difference : compare->vat_difference;
        uint8_t count = payments ? BOOKS_AMOUNTS : BOOKS_RATES;
        for (uint8_t index = 0; index < count; index++) {
            if (view_devices_magnitude(difference[index]) <= FISCAL_TOLERANCE_CENTS) continue;
            if (!listed) view_devices_problem(problems, "  ", "; ");
            rows_literal(problems->builder, listed ? ", " : "differences above 1.00 EUR: ");
            listed = true;
            rows_literal(problems->builder, view_devices_figure_word(kind, index));
            rows_literal(problems->builder, " ");
            rows_cents(problems->builder, VIEW_DEVICES_KEY_AMOUNT, difference[index]);
        }
    }
}

static void view_devices_put_unlisted(view_devices_problems *problems, const view_devices_scope *scope,
                                      uint8_t device, bool scans) {
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        fiscal_key key = {.month_day = scope->month, .currency = VIEW_DEVICES_CURRENCY_EUR, .device = device, .kind = kind,
                          .source = BOOKS_REPORT_PRINTED};
        const books_fiscal_report_set *report = fiscal_report(scope->reads->fiscal, &key);
        if (scans ? report == NULL || report->file != 0u : report != NULL) continue;
        view_devices_problem(problems, "  ", "; ");
        rows_literal(problems->builder, scans ? "no scan: " : "missing: ");
        view_devices_put_label(problems->builder, scope->reads->fiscal, device);
        rows_literal(problems->builder, " ");
        rows_literal(problems->builder, view_devices_kind_word(kind));
        rows_literal(problems->builder, " report");
    }
}

static void view_devices_put_device_problems(view_devices_problems *problems, const view_devices_scope *scope, bool scans) {
    const fiscal_book *book = scope->reads->fiscal;
    const books_fiscal_device_set *record = NULL;
    for (uint8_t device = 1; (record = fiscal_device(book, device)) != NULL; device++) {
        if (!view_devices_mirrored(record, scope->register_kind) || !fiscal_active(book, device, scope->month)) continue;
        view_devices_put_unlisted(problems, scope, device, scans);
    }
}

static bool view_devices_printed_in_leva(const view_devices_scope *scope) {
    const fiscal_book *book = scope->reads->fiscal;
    const books_fiscal_device_set *record = NULL;
    for (uint8_t device = 1; (record = fiscal_device(book, device)) != NULL; device++) {
        if (!view_devices_mirrored(record, scope->register_kind)) continue;
        for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
            fiscal_key key = {.month_day = scope->month, .currency = VIEW_DEVICES_CURRENCY_BGN, .device = device,
                              .kind = kind, .source = BOOKS_REPORT_PRINTED};
            if (fiscal_report(book, &key) != NULL) return fiscal_active(book, device, scope->month);
        }
    }
    return false;
}

static void view_devices_put_verdict(rows *builder, const view_devices_scope *scope, const fiscal_compare *compare) {
    view_devices_problems problems = {.builder = builder};
    view_devices_put_differences(&problems, compare);
    view_devices_put_device_problems(&problems, scope, false);
    view_devices_put_device_problems(&problems, scope, true);
    if (view_devices_printed_in_leva(scope)) {
        view_devices_problem(&problems, "  ", "; ");
        rows_literal(builder, "printed in BGN: shown, not compared");
    }
    if (compare->has_vat != 0u && compare->vat_ok == 0u) {
        view_devices_problem(&problems, "  ", "; ");
        rows_literal(builder, "the groups' VAT does not add up");
    }
    rows_literal(builder, problems.any ? "\n" : "  ok\n");
}

void view_devices_put_comparison(rows *builder, const view_devices_inputs *reads, uint8_t register_kind, int32_t month) {
    fiscal_month asked = {.month_day = month, .register_kind = register_kind};
    view_devices_scope scope = {.reads = reads, .month = month, .register_kind = register_kind};
    fiscal_compare compare;
    if (!fiscal_compare_of(reads->fiscal, reads->sales, &asked, &compare)) {
        rows_literal(builder, "  Not available: sales.\n");
        return;
    }
    view_devices_put_figures(builder, &compare);
    rows_literal(builder, "  vat: report ");
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, compare.vat[FISCAL_VAT_TOTAL]);
    rows_literal(builder, ", from the groups ");
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, fiscal_register_groups_vat(reads->fiscal, &asked));
    rows_literal(builder, "\n");
    view_devices_put_verdict(builder, &scope, &compare);
}

void view_devices_put_register_block(rows *builder, const view_devices_inputs *reads, uint8_t register_kind,
                                     int32_t month) {
    const fiscal_book *book = reads->fiscal;
    const books_fiscal_device_set *record = NULL;
    bool mirrored = false;
    rows_literal(builder, view_devices_register_title(register_kind));
    rows_literal(builder, ":\n");
    for (uint8_t device = 1; (record = fiscal_device(book, device)) != NULL; device++) {
        if (!view_devices_mirrored(record, register_kind) || !fiscal_active(book, device, month)) continue;
        view_devices_put_mirrored_line(builder, reads, device, month);
        mirrored = true;
    }
    if (mirrored) view_devices_put_comparison(builder, reads, register_kind, month);
    for (uint8_t device = 1; (record = fiscal_device(book, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror == BOOKS_MIRROR_POS) continue;
        if (fiscal_active(book, device, month)) view_devices_put_outside_device(builder, reads, device, month);
    }
}
