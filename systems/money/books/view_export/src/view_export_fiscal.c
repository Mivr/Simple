#include "systems/money/books/view_export/src/view_export_glue.h"

static void view_export_put_device_head(view_export_csv *csv, const books_fiscal_device_set *record,
                                        const books_fiscal_report_set *report) {
    view_export_csv_word(csv, books_labels_register_word(record->register_kind));
    view_export_csv_next(csv);
    view_export_put_device(csv->builder, csv->reads->fiscal, report->device);
    view_export_csv_next(csv);
    view_export_csv_word(csv, books_labels_vendor_word(record->vendor));
    view_export_csv_next(csv);
    rows_text(csv->builder, VIEW_EXPORT_KEY_TEXT,
              (core_str_t){record->serial, record->serial_len < BOOKS_SERIAL_MAX ? record->serial_len : BOOKS_SERIAL_MAX});
    view_export_csv_next(csv);
}

static void view_export_put_report_head(view_export_csv *csv, const books_fiscal_report_set *report) {
    view_export_csv_word(csv, books_labels_kind_word(report->kind));
    view_export_csv_next(csv);
    view_export_csv_word(csv, report->source == BOOKS_REPORT_ZSUM ? "zsum" : "printed");
    view_export_csv_next(csv);
    view_export_csv_text(csv, words_currency_code(report->currency));
    view_export_csv_next(csv);
    view_export_csv_number(csv, report->first_z);
    view_export_csv_next(csv);
    view_export_csv_number(csv, report->last_z);
    view_export_csv_next(csv);
    view_export_csv_number(csv, report->z_count);
    view_export_csv_next(csv);
}

static void view_export_put_vat(view_export_csv *csv, const books_fiscal_report_set *report) {
    for (size_t index = 0; index < BOOKS_RATES; index++) {
        view_export_csv_amount(csv, report->amounts[index]);
        view_export_csv_next(csv);
    }
    for (size_t index = 0; index < BOOKS_RATES; index++) {
        books_labels_put_rate(csv->builder, VIEW_EXPORT_KEY_NUMBER, report->rates[index]);
        view_export_csv_next(csv);
    }
    view_export_csv_amount(csv, report->amounts[BOOKS_RATES]);
    view_export_csv_next(csv);
    view_export_csv_empty(csv, BOOKS_AMOUNTS);
}

static void view_export_put_payments(view_export_csv *csv, const books_fiscal_report_set *report) {
    view_export_csv_empty(csv, BOOKS_RATES + BOOKS_RATES + 1u);
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) {
        view_export_csv_amount(csv, report->amounts[index]);
        view_export_csv_next(csv);
    }
}

static void view_export_put_receipts(view_export_csv *csv, const books_fiscal_device_set *record) {
    fiscal_expected expected;
    if (record->mirror != BOOKS_MIRROR_POS ||
        !fiscal_expected_of(csv->reads->sales, record->register_kind, csv->month, &expected)) {
        view_export_csv_empty(csv, BOOKS_AMOUNTS - 1u);
        return;
    }
    view_export_csv_amount(csv, expected.cash_cents);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, expected.card_cents);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, expected.other_cents);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, expected.tip_cents);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, expected.refund_cents);
}

void view_export_fiscal(view_export_csv *csv) {
    const fiscal_book *fiscal = csv->reads->fiscal;
    view_export_csv_head(csv, "register;device;vendor;serial;kind;source;currency;first_z;last_z;z_count;group_a;group_b;"
                              "group_v;group_g;rate_a;rate_b;rate_v;rate_g;vat;cash;card;other;total;storno;receipts_cash;"
                              "receipts_card;receipts_other;receipts_tips;receipts_refunds");
    for (uint32_t place = 0; place < fiscal->n_reports && place < FISCAL_REPORTS_CAP; place++) {
        const books_fiscal_report_set *report = &fiscal->reports[place];
        const books_fiscal_device_set *record = fiscal_device(fiscal, report->device);
        if (report->month_day != csv->month || record == NULL) continue;
        view_export_csv_begin(csv);
        view_export_put_device_head(csv, record, report);
        view_export_put_report_head(csv, report);
        if (report->kind == BOOKS_REPORT_VAT) view_export_put_vat(csv, report);
        if (report->kind != BOOKS_REPORT_VAT) view_export_put_payments(csv, report);
        view_export_put_receipts(csv, record);
        view_export_csv_end(csv);
    }
}
