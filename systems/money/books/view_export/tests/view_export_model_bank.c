#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/tests/view_export_model.h"

static void count_line(model_csv *csv, uint32_t line_id) {
    const recon_matches *book = csv->state->matches;
    int64_t euro = 0;
    bool matched = false;
    if (bankbook_line_euro(csv->state->book, line_id, &euro)) {
        if (euro > 0) csv->in_cents += euro;
        if (euro < 0) csv->out_cents += euro;
        matched = line_id <= RECON_LINES_CAP && book->line_allocated[line_id - 1u] == euro && book->line_unbalanced[line_id - 1u] == 0;
    }
    if (!matched) csv->not_matched++;
}

static void put_head(model_csv *csv, const books_bankbook_line_set *line) {
    core_str_t label = {NULL, 0};
    bankbook_account_label(csv->state->book, line->account, &label);
    model_csv_begin(csv);
    model_csv_quoted(csv, label);
    model_csv_next(csv);
    model_csv_date(csv, line->booked_day);
    model_csv_next(csv);
    model_csv_date(csv, line->value_day != 0 ? line->value_day : line->booked_day);
    model_csv_next(csv);
    model_csv_cents(csv, line->amount_cents);
    model_csv_next(csv);
    if (line->balance_cents != BANKBOOK_NO_BALANCE) model_csv_cents(csv, line->balance_cents);
    model_csv_next(csv);
}

static void put_matches(model_csv *csv, uint32_t line_id) {
    uint32_t found[VIEW_EXPORT_LINE_MATCHES];
    size_t count = recon_matches_of(csv->state->matches, (recon_ref){.ref = line_id, .kind = BOOKS_MEMBER_LINE}, found,
                                    VIEW_EXPORT_LINE_MATCHES);
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) view_export_model_put(csv->out, " ");
        model_csv_number(csv, found[place]);
    }
}

static void put_line(model_csv *csv, uint32_t line_id, const books_bankbook_line_set *line) {
    const bankbook_book *book = csv->state->book;
    char ref[BANKBOOK_REF_TEXT_MAX + 1];
    size_t written = bankbook_ref_to_text(line->bank_ref, ref, sizeof ref);
    put_head(csv, line);
    model_csv_quoted(csv, bankbook_text(book, line_id, BOOKS_TEXT_NAME));
    model_csv_next(csv);
    model_csv_quoted(csv, bankbook_text(book, line_id, BOOKS_TEXT_PARTY_ACCOUNT));
    model_csv_next(csv);
    model_csv_quoted(csv, bankbook_text(book, line_id, BOOKS_TEXT_REFERENCE));
    model_csv_next(csv);
    model_put_str(csv->out, (core_str_t){ref, written < sizeof ref ? written : 0u});
    model_csv_next(csv);
    model_csv_quoted(csv, bankbook_kind_name(line->kind));
    model_csv_next(csv);
    model_csv_number(csv, line->rows);
    model_csv_next(csv);
    put_matches(csv, line_id);
    model_csv_next(csv);
    model_csv_quoted(csv, model_explain(csv->state, (recon_ref){.ref = line_id, .kind = BOOKS_MEMBER_LINE}));
    model_csv_end(csv);
}

void model_bank(model_csv *csv) {
    const books_bankbook_line_set *line;
    model_csv_head(csv, "account;booked;value;amount;balance_after;name;party_account;reference;bank_ref;kind;rows;match;"
                        "explained_by");
    for (uint32_t line_id = 1; (line = bankbook_line_of(csv->state->book, line_id)) != NULL; line_id++) {
        if (line->void_reason != 0u || eutime_month_first(line->booked_day) != csv->month) continue;
        count_line(csv, line_id);
        put_line(csv, line_id, line);
    }
}
