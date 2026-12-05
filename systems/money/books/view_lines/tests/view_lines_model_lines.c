#include <stdlib.h>
#include <string.h>

#include "systems/money/books/view_lines/tests/view_lines_model.h"

typedef struct {
    uint32_t id;
    int32_t day;
    uint32_t account;
    uint32_t statement;
    uint32_t seq;
} item;

static item items[MODEL_ORDER_MAX];
static const model_state *current;
static const books_answered *query;

static int compare(const void *left, const void *right) {
    const item *first = left;
    const item *second = right;
    if (first->day != second->day) return first->day < second->day ? -1 : 1;
    if (first->account != second->account) return first->account < second->account ? -1 : 1;
    if (first->statement != second->statement) return first->statement < second->statement ? -1 : 1;
    if (first->seq != second->seq) return first->seq < second->seq ? -1 : 1;
    if (first->id != second->id) return first->id < second->id ? -1 : 1;
    return 0;
}

static bool bank(void) {
    return query->source == BOOKS_FROM_BANK;
}

static const books_bankbook_line_set *line_of(uint32_t id) {
    if (id == 0u || id > current->book->n_lines || id > BOOKS_LINES_MAX) return NULL;
    return &current->book->lines[id - 1u].line;
}

static const money_ledger_shared_record *entry_of(uint32_t id) {
    if (id == 0u || id > current->ledger->n_entries || id > LEDGER_SHARED_ENTRIES_CAP) return NULL;
    return &current->ledger->entries[id - 1u];
}

static int64_t amount_of(uint32_t id) {
    int64_t euro = 0;
    const money_ledger_shared_record *entry;
    if (bank()) return bankbook_line_euro(current->book, id, &euro) ? euro : 0;
    entry = entry_of(id);
    if (entry->direction == LEDGER_SHARED_IN) return entry->amount_cents;
    return entry->direction == LEDGER_SHARED_OUT ? -(int64_t)entry->amount_cents : 0;
}

static bool voided(uint32_t id) {
    if (bank()) return line_of(id)->void_reason != 0u;
    return (entry_of(id)->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u;
}

static int64_t allocated_of(uint32_t id) {
    return bank() ? current->matches->line_allocated[id - 1u] : current->matches->cash_allocated[id - 1u];
}

static bool unbalanced_flag(uint32_t id) {
    return (bank() ? current->matches->line_unbalanced[id - 1u] : current->matches->cash_unbalanced[id - 1u]) != 0u;
}

static bool settled(uint32_t id) {
    int64_t euro = 0;
    if (voided(id)) return true;
    if (bank() && !bankbook_line_euro(current->book, id, &euro)) return false;
    if (!bank()) euro = entry_of(id)->direction == LEDGER_SHARED_OUT ? -(int64_t)entry_of(id)->amount_cents : entry_of(id)->amount_cents;
    return allocated_of(id) == euro && !unbalanced_flag(id);
}

static bool listed(uint32_t id) {
    if (query->status == BOOKS_STATUS_ALL) return true;
    return settled(id) == (query->status == BOOKS_STATUS_MATCHED);
}

static size_t collect(void) {
    size_t count = 0;
    uint32_t total = bank() ? current->book->n_lines : current->ledger->n_entries;
    uint32_t cap = bank() ? BOOKS_LINES_MAX : LEDGER_SHARED_ENTRIES_CAP;
    for (uint32_t id = 1; id <= total && id <= cap; id++) {
        const books_bankbook_line_set *line = bank() ? line_of(id) : NULL;
        int32_t day = bank() ? line->booked_day : entry_of(id)->night;
        if (day < query->from_day || day > query->to_day) continue;
        if (bank() && query->account != 0u && line->account != query->account) continue;
        items[count] = (item){.id = id, .day = day};
        if (bank()) items[count] = (item){id, day, line->account, line->statement, line->seq};
        count++;
    }
    qsort(items, count, sizeof items[0], compare);
    return count;
}

typedef struct {
    size_t count, listed_count, open_count;
    int64_t in_cents, out_cents, open_cents;
} totals;

static totals sums(size_t count) {
    totals sum = {0};
    for (size_t place = 0; place < count; place++) {
        uint32_t id = items[place].id;
        int64_t amount = amount_of(id);
        if (listed(id)) sum.listed_count++;
        if (voided(id)) continue;
        sum.count++;
        if (amount > 0) sum.in_cents = model_add(sum.in_cents, amount);
        if (amount < 0) sum.out_cents = model_add(sum.out_cents, amount);
        if (settled(id)) continue;
        sum.open_count++;
        sum.open_cents = model_add(sum.open_cents, model_magnitude(model_subtract(amount, allocated_of(id))));
    }
    return sum;
}

static void head(const totals *sum) {
    model_put(bank() ? "Bank lines " : "Cash entries ");
    if (query->month_day != 0) {
        model_month(query->month_day);
    } else {
        model_date(query->from_day);
        model_put(" to ");
        model_date(query->to_day);
    }
    if (query->account != 0u) {
        model_put(" of ");
        model_account_label(current->book, query->account);
    }
    model_put(": ");
    model_count(sum->count, bank() ? "line" : "entry", bank() ? "lines" : "entries");
    model_put(", in ");
    model_eur(sum->in_cents);
    model_put(", out ");
    model_eur(sum->out_cents);
    model_put(bank() ? "; unmatched " : "; unexplained ");
    model_u64(sum->open_count);
    model_put(", ");
    model_eur(sum->open_cents);
    model_put(".\n");
}

static size_t matches_of(uint32_t id, uint32_t *ids) {
    const recon_matches *book = current->matches;
    uint32_t members = book->n_members < RECON_MEMBERS_CAP ? book->n_members : RECON_MEMBERS_CAP;
    uint32_t matches = book->n_matches < RECON_MATCHES_CAP ? book->n_matches : RECON_MATCHES_CAP;
    size_t count = 0;
    for (uint32_t place = 0; place < members; place++) {
        const recon_member *member = &book->members[place];
        bool right = member->kind == (bank() ? BOOKS_MEMBER_LINE : BOOKS_MEMBER_CASH) && member->ref == id;
        bool live = member->match != 0u && member->match <= matches && (book->matches[member->match - 1u].flags & RECON_MATCH_DISSOLVED) == 0u;
        size_t at = count;
        if (!right || !live) continue;
        if (count == RECON_SUBJECT_MATCHES_MAX && member->match >= ids[count - 1u]) continue;
        if (count == RECON_SUBJECT_MATCHES_MAX) at = count - 1u;
        while (at > 0u && member->match < ids[at - 1u]) {
            ids[at] = ids[at - 1u];
            at--;
        }
        ids[at] = member->match;
        if (count < RECON_SUBJECT_MATCHES_MAX) count++;
    }
    return count;
}

static void put_ids(const uint32_t *ids, size_t count) {
    model_put("(match ");
    for (size_t place = 0; place < count; place++) {
        if (place > 0u) model_put(", ");
        model_u64(ids[place]);
    }
    model_put(")");
}

static void state_text(uint32_t id) {
    uint32_t ids[RECON_SUBJECT_MATCHES_MAX];
    size_t count = matches_of(id, ids);
    uint32_t unbalanced = 0;
    for (size_t place = 0; place < count && unbalanced == 0u; place++) {
        if ((current->matches->matches[ids[place] - 1u].flags & RECON_MATCH_BALANCED) == 0u) unbalanced = ids[place];
    }
    if (count == 0u) {
        model_put("unmatched");
    } else if (settled(id)) {
        model_put(count == 1u && model_in_transit(current->matches, ids[0]) ? "in transit " : "matched ");
        put_ids(ids, count);
    } else if (unbalanced != 0u) {
        model_put("in unbalanced match ");
        model_u64(unbalanced);
    } else {
        model_put("partly matched ");
        model_cents(model_magnitude(allocated_of(id)));
        model_put(" of ");
        model_eur(model_magnitude(amount_of(id)));
        model_put(" ");
        put_ids(ids, count);
    }
}

static void put_text_part(core_str_t text) {
    if (text.len == 0u) return;
    model_put(" | ");
    model_put_bytes(text.ptr, text.len);
}

static void bank_line(uint32_t id) {
    const books_bankbook_line_set *line = line_of(id);
    static const char *const voids[] = {"", "duplicate", "wrong_import", "other"};
    model_put("Line ");
    model_u64(id);
    model_put(" | ");
    model_date(line->booked_day);
    model_put(" | ");
    model_account_label(current->book, line->account);
    model_put(" | ");
    model_money(line->amount_cents, model_currency(current->book, line->account));
    model_put(" | ");
    model_put_bytes(bankbook_kind_name(line->kind).ptr, bankbook_kind_name(line->kind).len);
    put_text_part(bankbook_text(current->book, id, BOOKS_TEXT_NAME));
    put_text_part(bankbook_text(current->book, id, BOOKS_TEXT_REFERENCE));
    put_text_part(bankbook_text(current->book, id, BOOKS_TEXT_PARTY_ACCOUNT));
    model_put(" | ");
    if (line->void_reason == 0u) {
        state_text(id);
    } else {
        model_put("voided (");
        if (line->void_reason < 4u) model_put(voids[line->void_reason]);
        else {
            model_put("reason ");
            model_u64(line->void_reason);
        }
        model_put(")");
    }
    if ((line->flags & BOOKS_LINE_AGGREGATE) != 0u) {
        model_put(" | sum of ");
        model_u64(line->rows);
        model_put(" rows");
        if (line->value_day != 0) {
            model_put(" | night ");
            model_date(line->value_day);
        }
    }
    model_put("\n");
}

static void cash_line(uint32_t id) {
    const money_ledger_shared_record *entry = entry_of(id);
    core_str_t who = money_ledger_shared_counterparty(current->ledger, id);
    core_str_t category = money_ledger_shared_category_name(entry->category);
    model_put("Cash ");
    model_u64(id);
    model_put(" | night ");
    model_date(entry->night);
    model_put(entry->direction == LEDGER_SHARED_IN ? " | in " : " | out ");
    model_eur(entry->amount_cents);
    model_put(" | ");
    model_put_bytes(category.ptr, category.len);
    model_put(" | ");
    if (who.len == 0u) model_put("(none)");
    else model_put_bytes(who.ptr, who.len);
    model_put(" | ");
    if ((entry->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) model_put("voided");
    else state_text(id);
    model_put("\n");
}

void model_lines(const model_state *state, const books_answered *answered) {
    size_t count;
    totals sum;
    size_t skipped = 0, shown = 0;
    bool cut = false;
    current = state;
    query = answered;
    count = collect();
    sum = sums(count);
    head(&sum);
    for (size_t place = 0; place < count && !cut; place++) {
        uint32_t id = items[place].id;
        size_t before = model_length();
        if (!listed(id)) continue;
        if (skipped < answered->offset) {
            skipped++;
            continue;
        }
        if (bank()) bank_line(id);
        else cash_line(id);
        cut = model_length() > MODEL_BUDGET - MODEL_RESERVE;
        if (cut) model_truncate(before);
        else shown++;
    }
    if (shown == 0u && !cut && answered->status != BOOKS_STATUS_ALL) {
        model_put(answered->status == BOOKS_STATUS_MATCHED ? "No matched " : "No unmatched ");
        model_put(bank() ? "lines.\n" : "entries.\n");
    }
    if (cut) {
        uint64_t consumed = (uint64_t)answered->offset + shown;
        model_u64(sum.listed_count > consumed ? sum.listed_count - consumed : 0u);
        model_put(" more not shown; call again with offset ");
        model_u64(consumed);
        model_put(".\n");
    }
}
