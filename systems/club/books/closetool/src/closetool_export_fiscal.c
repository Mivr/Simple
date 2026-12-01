#include "systems/club/books/closetool/src/closetool_export.h"

static void put_empty(closetool_csv_t *csv, size_t count) {
    while (count-- > 0) closetool_csv_next(csv);
}

static void put_head(closetool_csv_t *csv, const closetool_run_t *run, const fiscal_device_t *record,
                     const fiscal_report_t *report) {
    closetool_csv_word(csv, closetool_register_word(record->register_kind));
    closetool_csv_next(csv);
    closetool_put_device_label(csv->page.text, run, report->device);
    closetool_csv_next(csv);
    closetool_csv_word(csv, closetool_vendor_word(record->vendor));
    closetool_csv_next(csv);
    core_buf_put(csv->page.text, record->serial, record->serial_len < FISCAL_SERIAL_MAX ? record->serial_len
                                                                                        : FISCAL_SERIAL_MAX);
    closetool_csv_next(csv);
    closetool_csv_word(csv, closetool_kind_word(report->kind));
    closetool_csv_next(csv);
    closetool_csv_word(csv, report->source == FISCAL_SOURCE_ZSUM ? "zsum" : "printed");
    closetool_csv_next(csv);
    closetool_csv_text(csv, invoices_currency_code(report->currency));
    closetool_csv_next(csv);
    closetool_csv_number(csv, report->first_z);
    closetool_csv_next(csv);
    closetool_csv_number(csv, report->last_z);
    closetool_csv_next(csv);
    closetool_csv_number(csv, report->z_count);
    closetool_csv_next(csv);
}

static void put_vat(closetool_csv_t *csv, const fiscal_report_t *report) {
    size_t index;
    for (index = 0; index < FISCAL_RATES; index++) {
        closetool_csv_amount(csv, report->amounts[index]);
        closetool_csv_next(csv);
    }
    for (index = 0; index < FISCAL_RATES; index++) {
        closetool_put_rate(csv->page.text, report->rates[index]);
        closetool_csv_next(csv);
    }
    closetool_csv_amount(csv, report->amounts[FISCAL_VAT_TOTAL]);
    closetool_csv_next(csv);
    put_empty(csv, FISCAL_AMOUNTS);
}

static void put_payments(closetool_csv_t *csv, const fiscal_report_t *report) {
    size_t index;
    put_empty(csv, FISCAL_RATES + FISCAL_RATES + 1u);
    for (index = 0; index < FISCAL_AMOUNTS; index++) {
        closetool_csv_amount(csv, report->amounts[index]);
        closetool_csv_next(csv);
    }
}

static void put_receipts(closetool_csv_t *csv, const closetool_run_t *run, const fiscal_device_t *record,
                         int32_t month) {
    fiscal_expected_t *expected = &run->ctx->compare.expected;
    if (record->mirror != FISCAL_MIRROR_POS || !fiscal_expected(run->sales, record->register_kind, month, expected)) {
        put_empty(csv, FISCAL_AMOUNTS - 1u);
        return;
    }
    closetool_csv_amount(csv, expected->cash_cents);
    closetool_csv_next(csv);
    closetool_csv_amount(csv, expected->card_cents);
    closetool_csv_next(csv);
    closetool_csv_amount(csv, expected->other_cents);
    closetool_csv_next(csv);
    closetool_csv_amount(csv, expected->tip_cents);
    closetool_csv_next(csv);
    closetool_csv_amount(csv, expected->refund_cents);
}

void closetool_export_fiscal(closetool_run_t *run, int32_t month, closetool_csv_t *csv) {
    uint32_t position;
    closetool_put_line(csv->page.text,
                       "register;device;vendor;serial;kind;source;currency;first_z;last_z;z_count;group_a;group_b;group_v;"
                       "group_g;rate_a;rate_b;rate_v;rate_g;vat;cash;card;other;total;storno;receipts_cash;receipts_card;"
                       "receipts_other;receipts_tips;receipts_refunds");
    if (run->fiscal == NULL) return;
    for (position = 0; position < run->fiscal->n_reports && position < FISCAL_REPORTS_CAP; position++) {
        const fiscal_report_t *report = &run->fiscal->reports[position];
        const fiscal_device_t *record = fiscal_device(run->fiscal, report->device);
        if (report->month_day != month || record == NULL) continue;
        closetool_csv_begin(csv);
        put_head(csv, run, record, report);
        if (report->kind == FISCAL_REPORT_VAT) {
            put_vat(csv, report);
        } else {
            put_payments(csv, report);
        }
        put_receipts(csv, run, record, month);
        closetool_csv_end(csv);
    }
}
