#include <string.h>

#include "systems/money/books/rules/src/rules_part.h"

static int rules_order(int64_t left, int64_t right) {
    if (left == right) return 0;
    return left < right ? -1 : 1;
}

static int rules_compare(const books_bankbook_line_set *left, uint32_t left_place, const books_bankbook_line_set *right,
                         uint32_t right_place) {
    int order = rules_order(left->booked_day, right->booked_day);
    if (order == 0) order = rules_order(left->account, right->account);
    if (order == 0) order = rules_order(left->statement, right->statement);
    if (order == 0) order = rules_order(left->seq, right->seq);
    return order != 0 ? order : rules_order(left_place, right_place);
}

static bool rules_in_window(const books_bankbook_line_set *line, const rules_range *range) {
    if (range->account != 0 && line->account != range->account) return false;
    return line->booked_day >= range->from_day && line->booked_day <= range->to_day;
}

static uint32_t rules_line_after(const rules_inputs *reads, const rules_range *range, uint32_t last) {
    const books_bankbook_line_set *previous = rules_line(reads, last), *best = NULL;
    uint32_t used = rules_lines_used(reads), found = 0;
    if (last != 0 && previous == NULL) return 0;
    for (uint32_t place = 1; place <= used; place++) {
        const books_bankbook_line_set *line = &reads->book->lines[place - 1u].line;
        if (!rules_in_window(line, range)) continue;
        if (previous != NULL && rules_compare(line, place, previous, last) <= 0) continue;
        if (best != NULL && rules_compare(line, place, best, found) >= 0) continue;
        best = line;
        found = place;
    }
    return found;
}

static bool rules_later(int32_t night, uint32_t entry, int32_t than_night, uint32_t than_entry) {
    return night > than_night || (night == than_night && entry > than_entry);
}

static uint32_t rules_entry_after(const rules_inputs *reads, const rules_range *range, uint32_t last) {
    const money_ledger_shared_record *previous = rules_entry(reads, last);
    uint32_t used = rules_entries_used(reads), best = 0;
    if (last != 0 && previous == NULL) return 0;
    for (uint32_t entry = 1; entry <= used; entry++) {
        int32_t night = reads->ledger->entries[entry - 1u].night;
        if (night < range->from_day || night > range->to_day) continue;
        if (previous != NULL && !rules_later(night, entry, previous->night, last)) continue;
        if (best != 0 && !rules_later(reads->ledger->entries[best - 1u].night, best, night, entry)) continue;
        best = entry;
    }
    return best;
}

static bool rules_next_line(const rules_inputs *reads, const rules_range *range, rules_cursor *cursor,
                            rules_item *item) {
    for (uint32_t line = rules_line_after(reads, range, cursor->last); line != 0;
         line = rules_line_after(reads, range, line)) {
        cursor->last = line;
        if (rules_settled(reads, BOOKS_MEMBER_LINE, line)) continue;
        item->item = line;
        item->source = BOOKS_FROM_BANK;
        return true;
    }
    return false;
}

static bool rules_next_entry(const rules_inputs *reads, const rules_range *range, rules_cursor *cursor,
                             rules_item *item) {
    for (uint32_t entry = rules_entry_after(reads, range, cursor->last); entry != 0;
         entry = rules_entry_after(reads, range, entry)) {
        cursor->last = entry;
        if (rules_entry(reads, entry)->direction != LEDGER_SHARED_OUT) continue;
        if (rules_settled(reads, BOOKS_MEMBER_CASH, entry)) continue;
        item->item = entry;
        item->source = BOOKS_FROM_CASH;
        return true;
    }
    return false;
}

void rules_cursor_start(rules_cursor *cursor) {
    if (cursor != NULL) memset(cursor, 0, sizeof *cursor);
}

bool rules_next_item(const rules_inputs *reads, const rules_range *range, rules_cursor *cursor, rules_item *item) {
    if (!rules_reads_whole(reads) || range == NULL || cursor == NULL || item == NULL) return false;
    memset(item, 0, sizeof *item);
    if (range->source == BOOKS_FROM_CASH) return rules_next_entry(reads, range, cursor, item);
    return rules_next_line(reads, range, cursor, item);
}

bool rules_find(const rules_inputs *reads, rules_item *item) {
    if (item == NULL) return false;
    item->count = 0;
    if (!rules_reads_whole(reads)) return false;
    if (item->source == BOOKS_FROM_CASH) return rules_cash_rules(reads, item);
    return rules_bank_rules(reads, item) || rules_invoice_rules(reads, item);
}

bool rules_item_certain(const rules_item *item) {
    if (item == NULL) return false;
    for (uint32_t position = 0; position < item->count && position < RULES_CANDIDATES_MAX; position++) {
        if (item->candidates[position].certain != 0) return true;
    }
    return false;
}

bool rules_tally_of(const rules_inputs *reads, const rules_range *range, rules_tally *tally) {
    rules_cursor cursor;
    rules_item item;
    if (!rules_reads_whole(reads) || range == NULL || tally == NULL) return false;
    memset(tally, 0, sizeof *tally);
    rules_cursor_start(&cursor);
    while (rules_next_item(reads, range, &cursor, &item)) {
        tally->items++;
        if (rules_find(reads, &item) && rules_item_certain(&item)) tally->certain++;
    }
    return true;
}

static bool rules_applicable(const rules_candidate *candidate) {
    switch (candidate->rule) {
    case RULES_OWN_TRANSFER: return candidate->transit == 0;
    case RULES_CASH_MOVEMENT:
    case RULES_FEE_ROW:
    case RULES_CARD_SETTLEMENT:
    case RULES_REQUEST_BY_IBAN:
    case RULES_LINKED_INVOICES: return true;
    case RULES_CASH_ONLY: return candidate->reason == BOOKS_REASON_COUNT_DIFFERENCE;
    default: return false;
    }
}

const rules_candidate *rules_to_apply(const rules_item *item) {
    if (item == NULL) return NULL;
    for (uint32_t position = 0; position < item->count && position < RULES_CANDIDATES_MAX; position++) {
        const rules_candidate *candidate = &item->candidates[position];
        if (candidate->certain != 0 && rules_applicable(candidate)) return candidate;
    }
    return NULL;
}
