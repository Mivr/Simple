#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_export.h"

enum { ENTRY_MATCHES = 8 };

static bool documented_match(const closetool_run_t *run, uint32_t match) {
    const recon_match_t *record = recon_match(run->recon, match);
    uint32_t index;
    if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0) return false;
    for (index = record->first; index != 0 && index <= run->recon->n_members;) {
        const recon_member_rec_t *member = &run->recon->members[index - 1u];
        if (member->kind == RECON_INVOICE) return true;
        if (member->kind == RECON_REASON && member->reason != RECON_REASON_UNDOCUMENTED) return true;
        index = member->next > index ? member->next : 0;
    }
    return false;
}

static bool exported_entry(const closetool_run_t *run, uint32_t entry, const ledger_record_t *record) {
    uint32_t matches[ENTRY_MATCHES];
    size_t count, position;
    if (record->direction == LEDGER_IN) return true;
    if (run->recon == NULL) return false;
    count = recon_matches_of(run->recon, RECON_CASH, entry, matches, ENTRY_MATCHES);
    for (position = 0; position < count; position++) {
        if (documented_match(run, matches[position])) return true;
    }
    return false;
}

static void put_document(closetool_csv_t *csv, const closetool_run_t *run, uint32_t entry) {
    core_buf_t scratch;
    if (!core_buf_init(&scratch, (char *)run->ctx->rows, sizeof run->ctx->rows)) return;
    closetool_put_explained(&scratch, run, RECON_CASH, entry);
    closetool_csv_text(csv, core_buf_str(&scratch));
}

static void put_entry(closetool_csv_t *csv, const closetool_run_t *run, uint32_t entry, const ledger_record_t *record) {
    closetool_csv_begin(csv);
    closetool_csv_date(csv, record->night);
    closetool_csv_next(csv);
    closetool_csv_word(csv, record->direction == LEDGER_IN ? "in" : "out");
    closetool_csv_next(csv);
    closetool_csv_amount(csv, record->amount_cents);
    closetool_csv_next(csv);
    closetool_csv_text(csv, ledger_kind_name(record->kind));
    closetool_csv_next(csv);
    closetool_csv_text(csv, ledger_category_name(record->category));
    closetool_csv_next(csv);
    if (run->ledger_texts != NULL) closetool_csv_text(csv, ledger_counterparty(run->ledger_texts, entry));
    closetool_csv_next(csv);
    put_document(csv, run, entry);
    closetool_csv_end(csv);
}

static void put_counts(closetool_csv_t *csv, const closetool_run_t *run, int32_t month) {
    const ledger_count_t *count;
    uint32_t count_id;
    closetool_csv_begin(csv);
    closetool_put(csv->page.text, "night;count;counted;book;difference");
    closetool_csv_end(csv);
    for (count_id = 1; (count = ledger_count(run->ledger, count_id)) != NULL; count_id++) {
        if (eutime_month_first(count->night) != month) continue;
        csv->counts++;
        closetool_csv_begin(csv);
        closetool_csv_date(csv, count->night);
        closetool_csv_next(csv);
        closetool_csv_number(csv, count_id);
        closetool_csv_next(csv);
        closetool_csv_amount(csv, count->counted_cents);
        closetool_csv_next(csv);
        closetool_csv_amount(csv, count->book_cents);
        closetool_csv_next(csv);
        closetool_csv_amount(csv, count->counted_cents - count->book_cents);
        closetool_csv_end(csv);
    }
}

static bool cash_money_of(const closetool_run_t *run, const recon_member_rec_t *member, int32_t month) {
    const recon_match_t *record = recon_match(run->recon, member->match);
    const recon_member_rec_t *money;
    if (member->kind != RECON_REASON || member->reason != RECON_REASON_UNDOCUMENTED || record == NULL) return false;
    if ((record->flags & RECON_MATCH_DISSOLVED) != 0 || (record->flags & RECON_MATCH_BALANCED) == 0) return false;
    if (record->first == 0 || record->first > run->recon->n_members) return false;
    money = &run->recon->members[record->first - 1u];
    return money->kind == RECON_CASH && eutime_month_first(money->night) == month;
}

int64_t closetool_cash_without_documents(const closetool_run_t *run, int32_t month) {
    int64_t sum = 0;
    uint32_t position;
    if (run->recon == NULL) return 0;
    for (position = 0; position < run->recon->n_members && position < RECON_MEMBERS_CAP; position++) {
        const recon_member_rec_t *member = &run->recon->members[position];
        if (cash_money_of(run, member, month)) sum -= member->amount_cents;
    }
    return sum;
}

void closetool_export_cash(closetool_run_t *run, int32_t month, closetool_csv_t *csv) {
    const ledger_record_t *record;
    uint32_t entry;
    closetool_put_line(csv->page.text, "night;direction;amount;kind;category;counterparty;document");
    if (run->ledger == NULL) return;
    for (entry = 1; (record = ledger_entry(run->ledger, entry)) != NULL; entry++) {
        if ((record->flags & LEDGER_FLAG_VOIDED) != 0 || eutime_month_first(record->night) != month) continue;
        if (!exported_entry(run, entry, record)) continue;
        csv->entries++;
        put_entry(csv, run, entry, record);
    }
    put_counts(csv, run, month);
    closetool_csv_begin(csv);
    closetool_put(csv->page.text, ";;");
    closetool_csv_amount(csv, closetool_cash_without_documents(run, month));
    closetool_put(csv->page.text, ";;;cash without documents;");
    closetool_csv_end(csv);
}
