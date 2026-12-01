#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_export.h"

enum { STATEMENTS_LISTED = 64 };

static void count_part(closetool_run_t *run, int32_t month, closetool_part_t part, closetool_csv_t *csv) {
    core_buf_t sink;
    if (!core_buf_init(&sink, NULL, 0)) return;
    closetool_csv_start(csv, &sink, 0);
    part(run, month, csv);
}

static void put_closed(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    const monthend_month_t *row = monthend_month(run->months, month);
    const monthend_figures_t *figures = &row->figures;
    closetool_put(text, "Closed ");
    closetool_put_date(text, closetool_local_day(row->closed_utc));
    core_buf_put_char(text, ' ');
    closetool_put_clock(text, row->closed_utc);
    closetool_put(text, " by ");
    closetool_put_person(text, run, row->closed_by);
    closetool_put(text, " (close ");
    core_buf_put_u64(text, row->closes);
    closetool_put_line(text, ").");
    closetool_put(text, "Figures: bank net ");
    closetool_put_eur(text, figures->bank_net_cents);
    closetool_put(text, "; cash net ");
    closetool_put_eur(text, figures->cash_net_cents);
    closetool_put(text, "; invoices ");
    closetool_put_eur(text, figures->invoices_euro_cents);
    closetool_put(text, "; receipts ");
    closetool_put_eur(text, figures->receipts_cents);
    closetool_put(text, "; fiscal ");
    closetool_put_eur(text, figures->fiscal_cents);
    closetool_put_line(text, ".");
}

static void put_parts(core_buf_t *text, closetool_run_t *run, int32_t month) {
    closetool_csv_t csv;
    count_part(run, month, closetool_export_files, &csv);
    closetool_put(text, "Part files: ");
    closetool_put_count(text, csv.rows, "file", "files");
    closetool_put_line(text, ".");
    count_part(run, month, closetool_export_bank, &csv);
    closetool_put(text, "Part bank_lines: ");
    closetool_put_count(text, csv.rows, "line", "lines");
    closetool_put(text, ", in ");
    closetool_put_eur(text, csv.in_cents);
    closetool_put(text, ", out ");
    closetool_put_eur(text, csv.out_cents);
    closetool_put(text, ", ");
    if (csv.not_matched == 0) closetool_put(text, "all matched");
    if (csv.not_matched != 0) core_buf_put_u64(text, csv.not_matched);
    if (csv.not_matched != 0) closetool_put(text, " not matched");
    closetool_put_line(text, ".");
    count_part(run, month, closetool_export_fiscal, &csv);
    closetool_put(text, "Part fiscal: ");
    closetool_put_count(text, csv.rows, "row", "rows");
    closetool_put_line(text, ".");
}

static void put_documents(core_buf_t *text, closetool_run_t *run, int32_t month) {
    closetool_csv_t csv;
    count_part(run, month, closetool_export_purchases, &csv);
    closetool_put(text, "Part purchases: ");
    closetool_put_count(text, csv.rows, "invoice", "invoices");
    closetool_put(text, ", gross ");
    closetool_put_eur(text, csv.in_cents);
    closetool_put_line(text, ".");
    count_part(run, month, closetool_export_cash, &csv);
    closetool_put(text, "Part cash: ");
    closetool_put_count(text, csv.entries, "entry", "entries");
    closetool_put(text, ", ");
    closetool_put_count(text, csv.counts, "count", "counts");
    closetool_put(text, ", cash without documents ");
    closetool_put_eur(text, closetool_cash_without_documents(run, month));
    closetool_put_line(text, ".");
}

static void put_statements(core_buf_t *text, const closetool_run_t *run, const bankbook_account_t *account,
                           int32_t month) {
    uint16_t statements[STATEMENTS_LISTED];
    const bankbook_statement_t *last = NULL;
    const char *separator = " | statements ";
    size_t count = bankbook_statements_of(run->book, account->account, month, eutime_month_next(month) - 1,
                                          statements, STATEMENTS_LISTED), position;
    for (position = 0; position < count && position < STATEMENTS_LISTED; position++) {
        const bankbook_statement_t *held = bankbook_statement(run->book, statements[position]);
        if (held == NULL || held->void_reason != 0) continue;
        closetool_put(text, separator);
        core_buf_put_u64(text, held->statement);
        separator = ", ";
        if (last == NULL || held->to_day >= last->to_day) last = held;
    }
    if (last == NULL) {
        closetool_put_line(text, " | statements none | no closing");
        return;
    }
    closetool_put(text, " | closing ");
    closetool_put_money(text, last->closing_cents, account->currency);
    closetool_put(text, " on ");
    closetool_put_date(text, last->to_day);
    core_buf_put_char(text, '\n');
}

static void put_accounts(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    const bankbook_account_t *account;
    uint8_t account_id;
    for (account_id = 1; run->book != NULL && (account = bankbook_account(run->book, account_id)) != NULL; account_id++) {
        if (!bankbook_active(run->book, account_id, month, eutime_month_next(month) - 1)) continue;
        closetool_put(text, "Account ");
        core_buf_put_u64(text, account_id);
        core_buf_put_char(text, ' ');
        closetool_put_account_label(text, run, account_id);
        closetool_put(text, " | ");
        closetool_put_str(text, invoices_currency_code(account->currency));
        closetool_put(text, " | IBAN ");
        if (account->iban_len == 0) closetool_put(text, "none");
        core_buf_put(text, account->iban, account->iban_len < BANKBOOK_IBAN_MAX ? account->iban_len : 0u);
        put_statements(text, run, account, month);
    }
}

static void put_devices(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    const fiscal_device_t *record;
    uint8_t device;
    for (device = 1; run->fiscal != NULL && (record = fiscal_device(run->fiscal, device)) != NULL; device++) {
        if (!fiscal_active(run->fiscal, device, month)) continue;
        closetool_put(text, "Device ");
        core_buf_put_u64(text, device);
        core_buf_put_char(text, ' ');
        closetool_put_device_label(text, run, device);
        closetool_put(text, " | ");
        closetool_put(text, closetool_vendor_word(record->vendor));
        closetool_put(text, " | ");
        closetool_put(text, closetool_register_word(record->register_kind));
        closetool_put(text, record->mirror == FISCAL_MIRROR_POS ? " | pos " : " | not mirrored");
        if (record->mirror == FISCAL_MIRROR_POS) core_buf_put_u64(text, record->pos_register);
        closetool_put(text, " | ");
        closetool_put_both_held(text, run, device, month);
        core_buf_put_char(text, '\n');
    }
}

static void put_waivers(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    uint32_t position;
    for (position = 0; position < run->months->n_marks && position < MONTHEND_MARKS_CAP; position++) {
        const monthend_mark_t *mark = &run->months->marks[position];
        if (mark->month_day != month || mark->action != MONTHEND_WAIVE) continue;
        closetool_put(text, "Waived: ");
        closetool_put_str(text, monthend_item_name(mark->item));
        closetool_put_waiver(text, run, mark);
        core_buf_put_char(text, '\n');
    }
}

static void put_transit(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    recon_transit_t transit;
    if (run->recon == NULL || !recon_transit(run->recon, run->book, run->ledger, month, &transit) ||
        transit.count == 0) {
        closetool_put_line(text, "In transit: none.");
        return;
    }
    closetool_put(text, "In transit: ");
    closetool_put_count(text, transit.count, "own transfer", "own transfers");
    closetool_put(text, ", ");
    closetool_put_eur(text, transit.euro_cents);
    closetool_put_line(text, ".");
}

void closetool_export_manifest(closetool_run_t *run, int32_t month, core_buf_t *text) {
    closetool_put(text, "Package ");
    closetool_put_month(text, month);
    core_buf_put_char(text, '\n');
    put_closed(text, run, month);
    put_parts(text, run, month);
    put_documents(text, run, month);
    put_accounts(text, run, month);
    put_devices(text, run, month);
    put_waivers(text, run, month);
    put_transit(text, run, month);
    closetool_put_line(text, "Staff schedule and hours: labour export.");
}
