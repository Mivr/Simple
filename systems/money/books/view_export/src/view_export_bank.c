#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/src/view_export_glue.h"

static void view_export_put_ref(view_export_csv *csv, const books_bankbook_line_set *line) {
    char shown[BANKBOOK_REF_TEXT_MAX + 1];
    size_t written = bankbook_ref_to_text(line->bank_ref, shown, sizeof shown);
    rows_text(csv->builder, VIEW_EXPORT_KEY_TEXT, (core_str_t){shown, written < sizeof shown ? written : 0u});
}

static void view_export_put_matches(view_export_csv *csv, uint32_t line) {
    uint32_t matches[VIEW_EXPORT_LINE_MATCHES];
    size_t count = recon_matches_of(csv->reads->matches, (recon_ref){.ref = line, .kind = BOOKS_MEMBER_LINE}, matches,
                                    VIEW_EXPORT_LINE_MATCHES);
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) rows_literal(csv->builder, " ");
        rows_unsigned(csv->builder, VIEW_EXPORT_KEY_NUMBER, matches[place]);
    }
}

void view_export_put_explained(view_export_csv *csv, recon_ref subject) {
    core_buf_t text;
    char *explained = csv->reads->scratch->explained;
    if (csv->builder == NULL || !core_buf_init(&text, explained, VIEW_EXPORT_EXPLAINED_BYTES)) return;
    view_export_explain(&text, csv->reads, subject);
    view_export_csv_text(csv, core_buf_str(&text));
}

static void view_export_put_line_head(view_export_csv *csv, const books_bankbook_line_set *line) {
    core_str_t label;
    bankbook_account_label(csv->reads->book, line->account, &label);
    view_export_csv_begin(csv);
    view_export_csv_text(csv, label);
    view_export_csv_next(csv);
    view_export_csv_date(csv, line->booked_day);
    view_export_csv_next(csv);
    view_export_csv_date(csv, line->value_day != 0 ? line->value_day : line->booked_day);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, line->amount_cents);
    view_export_csv_next(csv);
    if (line->balance_cents != BANKBOOK_NO_BALANCE) view_export_csv_amount(csv, line->balance_cents);
    view_export_csv_next(csv);
}

static void view_export_put_line(view_export_csv *csv, uint32_t line_id, const books_bankbook_line_set *line) {
    const bankbook_book *book = csv->reads->book;
    view_export_put_line_head(csv, line);
    view_export_csv_text(csv, bankbook_text(book, line_id, BOOKS_TEXT_NAME));
    view_export_csv_next(csv);
    view_export_csv_text(csv, bankbook_text(book, line_id, BOOKS_TEXT_PARTY_ACCOUNT));
    view_export_csv_next(csv);
    view_export_csv_text(csv, bankbook_text(book, line_id, BOOKS_TEXT_REFERENCE));
    view_export_csv_next(csv);
    view_export_put_ref(csv, line);
    view_export_csv_next(csv);
    view_export_csv_text(csv, bankbook_kind_name(line->kind));
    view_export_csv_next(csv);
    view_export_csv_number(csv, line->rows);
    view_export_csv_next(csv);
    view_export_put_matches(csv, line_id);
    view_export_csv_next(csv);
    view_export_put_explained(csv, (recon_ref){.ref = line_id, .kind = BOOKS_MEMBER_LINE});
    view_export_csv_end(csv);
}

static void view_export_count_line(view_export_csv *csv, uint32_t line_id, const books_bankbook_line_set *line) {
    recon_line facts = {.line = line_id, .known = 1, .booked_day = line->booked_day};
    int64_t euro = 0;
    if (bankbook_line_euro(csv->reads->book, line_id, &euro)) {
        if (euro > 0) csv->in_cents += euro;
        if (euro < 0) csv->out_cents += euro;
        facts.has_euro = 1;
        facts.euro_cents = euro;
    }
    if (!recon_line_matched(csv->reads->matches, &facts)) csv->not_matched++;
}

void view_export_bank(view_export_csv *csv) {
    const books_bankbook_line_set *line;
    view_export_csv_head(csv, "account;booked;value;amount;balance_after;name;party_account;reference;bank_ref;"
                              "kind;rows;match;explained_by");
    for (uint32_t line_id = 1; (line = bankbook_line_of(csv->reads->book, line_id)) != NULL; line_id++) {
        if (line->void_reason != 0u || eutime_month_first(line->booked_day) != csv->month) continue;
        view_export_count_line(csv, line_id, line);
        view_export_put_line(csv, line_id, line);
    }
}
