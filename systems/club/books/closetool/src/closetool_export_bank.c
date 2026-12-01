#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_export.h"

enum { MATCHES_SHOWN = 8 };

static void put_label(closetool_csv_t *csv, const closetool_run_t *run, uint8_t account) {
    const bankbook_account_t *record = bankbook_account(run->book, account);
    core_str_t label = core_str_from_cstr("");
    if (record != NULL) {
        label.ptr = record->label;
        label.len = record->label_len < sizeof record->label ? record->label_len : sizeof record->label;
    }
    closetool_csv_text(csv, label);
}

static void put_ref(closetool_csv_t *csv, const bankbook_line_t *line) {
    char shown[BANKBOOK_REF_TEXT_MAX + 1];
    size_t written = bankbook_ref_to_text(line->bank_ref, shown, sizeof shown);
    core_buf_put(csv->page.text, shown, written < sizeof shown ? written : 0u);
}

static void put_matches(closetool_csv_t *csv, const closetool_run_t *run, uint32_t line) {
    uint32_t matches[MATCHES_SHOWN];
    size_t count, position;
    if (run->recon == NULL) return;
    count = recon_matches_of(run->recon, RECON_LINE, line, matches, MATCHES_SHOWN);
    for (position = 0; position < count; position++) {
        if (position > 0) core_buf_put_char(csv->page.text, ' ');
        core_buf_put_u64(csv->page.text, matches[position]);
    }
}

static void put_explained(closetool_csv_t *csv, const closetool_run_t *run, uint32_t line) {
    core_buf_t scratch;
    if (!core_buf_init(&scratch, (char *)run->ctx->rows, sizeof run->ctx->rows)) return;
    closetool_put_explained(&scratch, run, RECON_LINE, line);
    closetool_csv_text(csv, core_buf_str(&scratch));
}

static void put_texts(closetool_csv_t *csv, const closetool_run_t *run, uint32_t line) {
    closetool_csv_text(csv, bankbook_text(run->book, line, BANKBOOK_TEXT_NAME));
    closetool_csv_next(csv);
    closetool_csv_text(csv, bankbook_text(run->book, line, BANKBOOK_TEXT_PARTY_ACCOUNT));
    closetool_csv_next(csv);
    closetool_csv_text(csv, bankbook_text(run->book, line, BANKBOOK_TEXT_REFERENCE));
    closetool_csv_next(csv);
}

static void put_line(closetool_csv_t *csv, const closetool_run_t *run, uint32_t line_id, const bankbook_line_t *line) {
    closetool_csv_begin(csv);
    put_label(csv, run, line->account);
    closetool_csv_next(csv);
    closetool_csv_date(csv, line->booked_day);
    closetool_csv_next(csv);
    closetool_csv_date(csv, line->value_day != 0 ? line->value_day : line->booked_day);
    closetool_csv_next(csv);
    closetool_csv_amount(csv, line->amount_cents);
    closetool_csv_next(csv);
    if (line->balance_cents != BANKBOOK_NO_BALANCE) closetool_csv_amount(csv, line->balance_cents);
    closetool_csv_next(csv);
    put_texts(csv, run, line_id);
    put_ref(csv, line);
    closetool_csv_next(csv);
    closetool_csv_text(csv, bankbook_kind_name(line->kind));
    closetool_csv_next(csv);
    closetool_csv_number(csv, line->rows);
    closetool_csv_next(csv);
    put_matches(csv, run, line_id);
    closetool_csv_next(csv);
    put_explained(csv, run, line_id);
    closetool_csv_end(csv);
}

static void count_line(closetool_csv_t *csv, const closetool_run_t *run, uint32_t line_id) {
    int64_t euro = 0;
    if (bankbook_line_euro(run->book, line_id, &euro)) {
        if (euro > 0) csv->in_cents += euro;
        if (euro < 0) csv->out_cents += euro;
    }
    if (run->recon == NULL || !recon_line_matched(run->recon, run->book, line_id)) csv->not_matched++;
}

void closetool_export_bank(closetool_run_t *run, int32_t month, closetool_csv_t *csv) {
    const bankbook_line_t *line;
    uint32_t line_id;
    closetool_put_line(csv->page.text, "account;booked;value;amount;balance_after;name;party_account;reference;bank_ref;"
                                       "kind;rows;match;explained_by");
    if (run->book == NULL) return;
    for (line_id = 1; (line = bankbook_line(run->book, line_id)) != NULL; line_id++) {
        if (line->void_reason != 0 || eutime_month_first(line->booked_day) != month) continue;
        count_line(csv, run, line_id);
        put_line(csv, run, line_id, line);
    }
}
