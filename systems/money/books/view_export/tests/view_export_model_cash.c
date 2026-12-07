#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/tests/view_export_model.h"

static bool exported(const model_state *state, uint32_t entry, const money_ledger_shared_record *record) {
    uint32_t found[VIEW_EXPORT_ENTRY_MATCHES];
    size_t count;
    if (record->direction == LEDGER_SHARED_IN) return true;
    count = recon_matches_of(state->matches, (recon_ref){.ref = entry, .kind = BOOKS_MEMBER_CASH}, found, VIEW_EXPORT_ENTRY_MATCHES);
    for (size_t place = 0; place < count; place++) {
        if (model_documented(state, found[place])) return true;
    }
    return false;
}

static void put_entry(model_csv *csv, uint32_t entry, const money_ledger_shared_record *record) {
    model_csv_begin(csv);
    model_csv_date(csv, record->night);
    model_csv_next(csv);
    view_export_model_put(csv->out, record->direction == LEDGER_SHARED_IN ? "in" : "out");
    model_csv_next(csv);
    model_csv_cents(csv, record->amount_cents);
    model_csv_next(csv);
    model_csv_quoted(csv, money_ledger_shared_kind_name(record->kind));
    model_csv_next(csv);
    model_csv_quoted(csv, money_ledger_shared_category_name(record->category));
    model_csv_next(csv);
    model_csv_quoted(csv, money_ledger_shared_counterparty(csv->state->ledger, entry));
    model_csv_next(csv);
    model_csv_quoted(csv, model_explain(csv->state, (recon_ref){.ref = entry, .kind = BOOKS_MEMBER_CASH}));
    model_csv_end(csv);
}

static void put_count(model_csv *csv, uint32_t count_id, const money_ledger_shared_count *count) {
    csv->counts++;
    model_csv_begin(csv);
    model_csv_date(csv, count->night);
    model_csv_next(csv);
    model_csv_number(csv, count_id);
    model_csv_next(csv);
    model_csv_cents(csv, count->counted_cents);
    model_csv_next(csv);
    model_csv_cents(csv, count->book_cents);
    model_csv_next(csv);
    model_csv_cents(csv, count->counted_cents - count->book_cents);
    model_csv_end(csv);
}

void model_cash(model_csv *csv) {
    const money_ledger_shared_ledger *ledger = csv->state->ledger;
    model_csv_head(csv, "night;direction;amount;kind;category;counterparty;document");
    for (uint32_t entry = 1; entry <= ledger->n_entries; entry++) {
        const money_ledger_shared_record *record = &ledger->entries[entry - 1u];
        if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u || eutime_month_first(record->night) != csv->month) continue;
        if (!exported(csv->state, entry, record)) continue;
        csv->entries++;
        put_entry(csv, entry, record);
    }
    model_csv_begin(csv);
    view_export_model_put(csv->out, "night;count;counted;book;difference");
    model_csv_end(csv);
    for (uint32_t count_id = 1; count_id <= ledger->n_counts; count_id++) {
        const money_ledger_shared_count *count = &ledger->counts[count_id - 1u];
        if (eutime_month_first(count->night) == csv->month) put_count(csv, count_id, count);
    }
    model_csv_begin(csv);
    view_export_model_put(csv->out, ";;");
    model_csv_cents(csv, model_cash_without_documents(csv->state, csv->month));
    view_export_model_put(csv->out, ";;;cash without documents;");
    model_csv_end(csv);
}
