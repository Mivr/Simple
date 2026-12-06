#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/src/view_export_glue.h"

static bool view_export_documented(const view_export_inputs *reads, uint32_t match) {
    const recon_matches *book = reads->matches;
    const recon_member **members = reads->scratch->inner;
    const recon_match *record = recon_match_of(book, match);
    size_t count;
    if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0u) return false;
    count = recon_members_of(book, match, members, RECON_MATCH_MEMBERS_MAX);
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == BOOKS_MEMBER_INVOICE) return true;
        if (members[place]->kind == BOOKS_MEMBER_REASON && members[place]->reason != BOOKS_REASON_UNDOCUMENTED) return true;
    }
    return false;
}

static bool view_export_exported(const view_export_csv *csv, uint32_t entry, const money_ledger_shared_record *record) {
    uint32_t matches[VIEW_EXPORT_ENTRY_MATCHES];
    size_t count;
    if (record->direction == LEDGER_SHARED_IN) return true;
    count = recon_matches_of(csv->reads->matches, (recon_ref){.ref = entry, .kind = BOOKS_MEMBER_CASH}, matches,
                             VIEW_EXPORT_ENTRY_MATCHES);
    for (size_t place = 0; place < count; place++) {
        if (view_export_documented(csv->reads, matches[place])) return true;
    }
    return false;
}

static void view_export_put_entry(view_export_csv *csv, uint32_t entry, const money_ledger_shared_record *record) {
    view_export_csv_begin(csv);
    view_export_csv_date(csv, record->night);
    view_export_csv_next(csv);
    view_export_csv_word(csv, record->direction == LEDGER_SHARED_IN ? "in" : "out");
    view_export_csv_next(csv);
    view_export_csv_amount(csv, record->amount_cents);
    view_export_csv_next(csv);
    view_export_csv_text(csv, money_ledger_shared_kind_name(record->kind));
    view_export_csv_next(csv);
    view_export_csv_text(csv, money_ledger_shared_category_name(record->category));
    view_export_csv_next(csv);
    view_export_csv_text(csv, money_ledger_shared_counterparty(csv->reads->ledger, entry));
    view_export_csv_next(csv);
    view_export_put_explained(csv, (recon_ref){.ref = entry, .kind = BOOKS_MEMBER_CASH});
    view_export_csv_end(csv);
}

static void view_export_put_count(view_export_csv *csv, uint32_t count_id, const money_ledger_shared_count *count) {
    csv->counts++;
    view_export_csv_begin(csv);
    view_export_csv_date(csv, count->night);
    view_export_csv_next(csv);
    view_export_csv_number(csv, count_id);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, count->counted_cents);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, count->book_cents);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, count->counted_cents - count->book_cents);
    view_export_csv_end(csv);
}

static void view_export_put_counts(view_export_csv *csv) {
    const money_ledger_shared_count *count;
    view_export_csv_begin(csv);
    view_export_csv_literal(csv, "night;count;counted;book;difference");
    view_export_csv_end(csv);
    for (uint32_t count_id = 1; (count = money_ledger_shared_count_of(csv->reads->ledger, count_id)) != NULL; count_id++) {
        if (eutime_month_first(count->night) == csv->month) view_export_put_count(csv, count_id, count);
    }
}

static bool view_export_cash_money_of(const recon_matches *book, const recon_member *member, int32_t month) {
    const recon_match *record = recon_match_of(book, member->match);
    const recon_member *money = NULL;
    if (member->kind != BOOKS_MEMBER_REASON || member->reason != BOOKS_REASON_UNDOCUMENTED || record == NULL) return false;
    if ((record->flags & RECON_MATCH_DISSOLVED) != 0u || (record->flags & RECON_MATCH_BALANCED) == 0u) return false;
    if (recon_members_of(book, member->match, &money, 1) == 0u) return false;
    return money->kind == BOOKS_MEMBER_CASH && eutime_month_first(money->night) == month;
}

int64_t view_export_cash_without_documents(const view_export_inputs *reads, int32_t month) {
    const recon_matches *book = reads->matches;
    int64_t sum = 0;
    for (uint32_t place = 0; place < book->n_members && place < RECON_MEMBERS_CAP; place++) {
        if (view_export_cash_money_of(book, &book->members[place], month)) sum -= book->members[place].amount_cents;
    }
    return sum;
}

void view_export_cash(view_export_csv *csv) {
    const money_ledger_shared_record *record;
    view_export_csv_head(csv, "night;direction;amount;kind;category;counterparty;document");
    for (uint32_t entry = 1; (record = money_ledger_shared_entry(csv->reads->ledger, entry)) != NULL; entry++) {
        if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u || eutime_month_first(record->night) != csv->month) continue;
        if (!view_export_exported(csv, entry, record)) continue;
        csv->entries++;
        view_export_put_entry(csv, entry, record);
    }
    view_export_put_counts(csv);
    view_export_csv_begin(csv);
    view_export_csv_literal(csv, ";;");
    view_export_csv_amount(csv, view_export_cash_without_documents(csv->reads, csv->month));
    view_export_csv_literal(csv, ";;;cash without documents;");
    view_export_csv_end(csv);
}
