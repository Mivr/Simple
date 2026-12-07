#include <stdlib.h>
#include <string.h>

#include "systems/money/books/view_lines/tests/view_lines_model.h"

typedef struct sort_row {
    uint32_t number;
    int32_t day;
    uint32_t account;
    uint32_t statement;
    uint32_t seq;
} sort_row;

typedef struct totals {
    size_t count;
    size_t listed_count;
    size_t open_count;
    int64_t in_cents;
    int64_t out_cents;
    int64_t open_cents;
} totals;

static sort_row rows_held[MODEL_ORDER_MAX];
static const model_state *current;
static const books_answered *query;

static int order_of(int64_t first, int64_t second) {
    if (first == second) return 0;
    return first < second ? -1 : 1;
}

static int compare(const void *left, const void *right) {
    const sort_row *first = left;
    const sort_row *second = right;
    int order = order_of(first->day, second->day);
    if (order == 0) order = order_of(first->account, second->account);
    if (order == 0) order = order_of(first->statement, second->statement);
    if (order == 0) order = order_of(first->seq, second->seq);
    return order != 0 ? order : order_of(first->number, second->number);
}

static bool bank(void) {
    return query->source == BOOKS_FROM_BANK;
}

static const books_bankbook_line_set *line_of(uint32_t number) {
    if (number == 0u || number > current->book->n_lines || number > BOOKS_LINES_MAX) return NULL;
    return &current->book->lines[number - 1u].line;
}

static const money_ledger_shared_record *entry_of(uint32_t number) {
    if (number == 0u || number > current->ledger->n_entries || number > LEDGER_SHARED_ENTRIES_CAP) return NULL;
    return &current->ledger->entries[number - 1u];
}

static int64_t cash_signed(uint32_t number) {
    const money_ledger_shared_record *entry = entry_of(number);
    return entry->direction == LEDGER_SHARED_OUT ? -(int64_t)entry->amount_cents : (int64_t)entry->amount_cents;
}

static int64_t amount_of(uint32_t number) {
    int64_t euro = 0;
    const money_ledger_shared_record *entry;
    if (bank()) return bankbook_line_euro(current->book, number, &euro) ? euro : 0;
    entry = entry_of(number);
    if (entry->direction == LEDGER_SHARED_IN) return entry->amount_cents;
    return entry->direction == LEDGER_SHARED_OUT ? -(int64_t)entry->amount_cents : 0;
}

static bool voided(uint32_t number) {
    if (bank()) return line_of(number)->void_reason != 0u;
    return (entry_of(number)->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u;
}

static int64_t allocated_of(uint32_t number) {
    return bank() ? current->matches->line_allocated[number - 1u] : current->matches->cash_allocated[number - 1u];
}

static bool unbalanced_flag(uint32_t number) {
    return (bank() ? current->matches->line_unbalanced[number - 1u] : current->matches->cash_unbalanced[number - 1u]) != 0u;
}

static bool settled(uint32_t number) {
    int64_t euro = 0;
    if (voided(number)) return true;
    if (bank() && !bankbook_line_euro(current->book, number, &euro)) return false;
    if (!bank()) euro = cash_signed(number);
    return allocated_of(number) == euro && !unbalanced_flag(number);
}

static bool listed(uint32_t number) {
    if (query->status == BOOKS_STATUS_ALL) return true;
    return settled(number) == (query->status == BOOKS_STATUS_MATCHED);
}

static bool in_window(uint32_t number, sort_row *row) {
    const books_bankbook_line_set *line = bank() ? line_of(number) : NULL;
    int32_t day = bank() ? line->booked_day : entry_of(number)->night;
    *row = (sort_row){.number = number, .day = day};
    if (day < query->from_day || day > query->to_day) return false;
    if (!bank()) return true;
    *row = (sort_row){number, day, line->account, line->statement, line->seq};
    return query->account == 0u || line->account == query->account;
}

static size_t collect(void) {
    size_t count = 0;
    uint32_t total = bank() ? current->book->n_lines : current->ledger->n_entries;
    uint32_t cap = bank() ? BOOKS_LINES_MAX : LEDGER_SHARED_ENTRIES_CAP;
    for (uint32_t number = 1; number <= total && number <= cap; number++) {
        if (in_window(number, &rows_held[count])) count++;
    }
    qsort(rows_held, count, sizeof rows_held[0], compare);
    return count;
}

static void count_row(totals *sum, uint32_t number) {
    int64_t amount = amount_of(number);
    if (listed(number)) sum->listed_count++;
    if (voided(number)) return;
    sum->count++;
    if (amount > 0) sum->in_cents = view_lines_model_add(sum->in_cents, amount);
    if (amount < 0) sum->out_cents = view_lines_model_add(sum->out_cents, amount);
    if (settled(number)) return;
    sum->open_count++;
    sum->open_cents = view_lines_model_add(sum->open_cents, view_lines_model_magnitude(model_subtract(amount, allocated_of(number))));
}

static totals sums(size_t count) {
    totals sum = {0};
    for (size_t place = 0; place < count; place++) count_row(&sum, rows_held[place].number);
    return sum;
}

static void head(const totals *sum) {
    view_lines_model_put(bank() ? "Bank lines " : "Cash entries ");
    if (query->month_day != 0) {
        view_lines_model_month(query->month_day);
    } else {
        view_lines_model_date(query->from_day);
        view_lines_model_put(" to ");
        view_lines_model_date(query->to_day);
    }
    if (query->account != 0u) {
        view_lines_model_put(" of ");
        model_account_label(current->book, query->account);
    }
    view_lines_model_put(": ");
    view_lines_model_count(sum->count, bank() ? "line" : "entry", bank() ? "lines" : "entries");
    view_lines_model_put(", in ");
    view_lines_model_eur(sum->in_cents);
    view_lines_model_put(", out ");
    view_lines_model_eur(sum->out_cents);
    view_lines_model_put(bank() ? "; unmatched " : "; unexplained ");
    view_lines_model_u64(sum->open_count);
    view_lines_model_put(", ");
    view_lines_model_eur(sum->open_cents);
    view_lines_model_put(".\n");
}

static bool holds_subject(const recon_member *member, uint32_t number) {
    uint32_t matches = current->matches->n_matches < RECON_MATCHES_CAP ? current->matches->n_matches : RECON_MATCHES_CAP;
    uint8_t kind = bank() ? BOOKS_MEMBER_LINE : BOOKS_MEMBER_CASH;
    if (member->kind != kind || member->ref != number) return false;
    if (member->match == 0u || member->match > matches) return false;
    return (current->matches->matches[member->match - 1u].flags & RECON_MATCH_DISSOLVED) == 0u;
}

static size_t insert_sorted(uint32_t *found, size_t count, uint32_t match) {
    size_t place = count;
    if (count == RECON_SUBJECT_MATCHES_MAX && match >= found[count - 1u]) return count;
    if (count == RECON_SUBJECT_MATCHES_MAX) place = count - 1u;
    while (place > 0u && match < found[place - 1u]) {
        found[place] = found[place - 1u];
        place--;
    }
    found[place] = match;
    return count < RECON_SUBJECT_MATCHES_MAX ? count + 1u : count;
}

static size_t matches_of(uint32_t number, uint32_t *found) {
    const recon_matches *book = current->matches;
    uint32_t members = book->n_members < RECON_MEMBERS_CAP ? book->n_members : RECON_MEMBERS_CAP;
    size_t count = 0;
    for (uint32_t place = 0; place < members; place++) {
        if (holds_subject(&book->members[place], number)) count = insert_sorted(found, count, book->members[place].match);
    }
    return count;
}

static void put_ids(const uint32_t *found, size_t count) {
    view_lines_model_put("(match ");
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) view_lines_model_put(", ");
        view_lines_model_u64(found[place]);
    }
    view_lines_model_put(")");
}

static uint32_t first_unbalanced(const uint32_t *found, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if ((current->matches->matches[found[place] - 1u].flags & RECON_MATCH_BALANCED) == 0u) return found[place];
    }
    return 0;
}

static void held_state(uint32_t number, const uint32_t *found, size_t count) {
    uint32_t unbalanced = first_unbalanced(found, count);
    if (settled(number)) {
        view_lines_model_put(count == 1u && model_in_transit(current->matches, found[0]) ? "in transit " : "matched ");
        put_ids(found, count);
    } else if (unbalanced != 0u) {
        view_lines_model_put("in unbalanced match ");
        view_lines_model_u64(unbalanced);
    } else {
        view_lines_model_put("partly matched ");
        view_lines_model_cents(view_lines_model_magnitude(allocated_of(number)));
        view_lines_model_put(" of ");
        view_lines_model_eur(view_lines_model_magnitude(amount_of(number)));
        view_lines_model_put(" ");
        put_ids(found, count);
    }
}

static void state_text(uint32_t number) {
    static uint32_t found[RECON_SUBJECT_MATCHES_MAX];
    size_t count = matches_of(number, found);
    if (count == 0u) view_lines_model_put("unmatched");
    else held_state(number, found, count);
}

static void put_text_part(core_str_t text) {
    if (text.len == 0u) return;
    view_lines_model_put(" | ");
    view_lines_model_put_bytes(text.ptr, text.len);
}

static void void_word(uint8_t reason) {
    static const char *const words[] = {"", "duplicate", "wrong_import", "other"};
    view_lines_model_put("voided (");
    if (reason < 4u) {
        view_lines_model_put(words[reason]);
    } else {
        view_lines_model_put("reason ");
        view_lines_model_u64(reason);
    }
    view_lines_model_put(")");
}

static void aggregate(const books_bankbook_line_set *line) {
    if ((line->flags & BOOKS_LINE_AGGREGATE) == 0u) return;
    view_lines_model_put(" | sum of ");
    view_lines_model_u64(line->rows);
    view_lines_model_put(" rows");
    if (line->value_day == 0) return;
    view_lines_model_put(" | night ");
    view_lines_model_date(line->value_day);
}

static void bank_line(uint32_t number) {
    const books_bankbook_line_set *line = line_of(number);
    core_str_t kind = bankbook_kind_name(line->kind);
    view_lines_model_put("Line ");
    view_lines_model_u64(number);
    view_lines_model_put(" | ");
    view_lines_model_date(line->booked_day);
    view_lines_model_put(" | ");
    model_account_label(current->book, line->account);
    view_lines_model_put(" | ");
    model_money(line->amount_cents, model_currency(current->book, line->account));
    view_lines_model_put(" | ");
    view_lines_model_put_bytes(kind.ptr, kind.len);
    put_text_part(bankbook_text(current->book, number, BOOKS_TEXT_NAME));
    put_text_part(bankbook_text(current->book, number, BOOKS_TEXT_REFERENCE));
    put_text_part(bankbook_text(current->book, number, BOOKS_TEXT_PARTY_ACCOUNT));
    view_lines_model_put(" | ");
    if (line->void_reason == 0u) state_text(number);
    else void_word(line->void_reason);
    aggregate(line);
    view_lines_model_put("\n");
}

static void cash_line(uint32_t number) {
    const money_ledger_shared_record *entry = entry_of(number);
    core_str_t who = money_ledger_shared_counterparty(current->ledger, number);
    core_str_t category = money_ledger_shared_category_name(entry->category);
    view_lines_model_put("Cash ");
    view_lines_model_u64(number);
    view_lines_model_put(" | night ");
    view_lines_model_date(entry->night);
    view_lines_model_put(entry->direction == LEDGER_SHARED_IN ? " | in " : " | out ");
    view_lines_model_eur(entry->amount_cents);
    view_lines_model_put(" | ");
    view_lines_model_put_bytes(category.ptr, category.len);
    view_lines_model_put(" | ");
    if (who.len == 0u) view_lines_model_put("(none)");
    else view_lines_model_put_bytes(who.ptr, who.len);
    view_lines_model_put(" | ");
    if ((entry->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) view_lines_model_put("voided");
    else state_text(number);
    view_lines_model_put("\n");
}

typedef struct paging {
    size_t skipped;
    size_t shown;
    bool cut;
} paging;

static void page_row(uint32_t number, paging *page) {
    size_t before = view_lines_model_length();
    if (!listed(number)) return;
    if (page->skipped < query->offset) {
        page->skipped++;
        return;
    }
    if (bank()) bank_line(number);
    else cash_line(number);
    page->cut = view_lines_model_length() > MODEL_BUDGET - MODEL_RESERVE;
    if (page->cut) view_lines_model_truncate(before);
    else page->shown++;
}

static void tail_lines(const totals *sum, const paging *page) {
    uint64_t consumed = (uint64_t)query->offset + page->shown;
    if (page->shown == 0u && !page->cut && query->status != BOOKS_STATUS_ALL) {
        view_lines_model_put(query->status == BOOKS_STATUS_MATCHED ? "No matched " : "No unmatched ");
        view_lines_model_put(bank() ? "lines.\n" : "entries.\n");
    }
    if (!page->cut) return;
    view_lines_model_u64(sum->listed_count > consumed ? sum->listed_count - consumed : 0u);
    view_lines_model_put(" more not shown; call again with offset ");
    view_lines_model_u64(consumed);
    view_lines_model_put(".\n");
}

void view_lines_model_lines(const model_state *state, const books_answered *answered) {
    paging page = {0, 0, false};
    totals sum;
    size_t count;
    current = state;
    query = answered;
    count = collect();
    sum = sums(count);
    head(&sum);
    for (size_t place = 0; place < count && !page.cut; place++) page_row(rows_held[place].number, &page);
    tail_lines(&sum, &page);
}
