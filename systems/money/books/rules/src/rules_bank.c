#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/rules/src/rules_part.h"

static bool rules_other_side(const rules_inputs *reads, const books_bankbook_line_set *line, uint32_t mine,
                             uint32_t other) {
    const books_bankbook_line_set *held = rules_line(reads, other);
    if (held == NULL || held->account == line->account || held->void_reason != 0) return false;
    if (rules_day_gap(held->booked_day, line->booked_day) > RULES_NEAR_DAYS) return false;
    if (rules_settled(reads, BOOKS_MEMBER_LINE, other)) return false;
    return rules_open(reads, BOOKS_MEMBER_LINE, other) == -rules_open(reads, BOOKS_MEMBER_LINE, mine);
}

static uint32_t rules_sides_of(const rules_inputs *reads, uint32_t mine) {
    const books_bankbook_line_set *line = rules_line(reads, mine);
    uint32_t seen = 0, used = rules_lines_used(reads);
    if (line == NULL) return 0;
    for (uint32_t other = 1; other <= used; other++) {
        if (rules_other_side(reads, line, mine, other)) seen++;
    }
    return seen;
}

static bool rules_in_transit_kind(const books_bankbook_line_set *line) {
    return line->kind == RULES_KIND_OWN_TRANSFER || line->kind == RULES_KIND_PAYOUT ||
           line->kind == RULES_KIND_CASH_DEPOSIT;
}

static bool rules_in_transit(const books_bankbook_line_set *line, rules_item *item) {
    rules_candidate found = rules_candidate_of(RULES_OWN_TRANSFER, BOOKS_MEMBER_REASON);
    uint32_t seen = 0;
    if (!rules_in_transit_kind(line)) return false;
    if (line->booked_day < eutime_month_next(eutime_month_first(line->booked_day)) - RULES_NEAR_DAYS) return false;
    found.reason = BOOKS_REASON_OWN_TRANSFER;
    found.transit = 1;
    rules_keep(item, &found, &seen);
    return true;
}

static bool rules_own_transfer(const rules_inputs *reads, const books_bankbook_line_set *line, rules_item *item) {
    rules_candidate found = rules_candidate_of(RULES_OWN_TRANSFER, BOOKS_MEMBER_LINE);
    uint32_t seen = 0, used = rules_lines_used(reads);
    for (uint32_t other = 1; other <= used; other++) {
        if (!rules_other_side(reads, line, item->item, other)) continue;
        found.refs[0] = other;
        found.ref_count = 1;
        rules_keep(item, &found, &seen);
    }
    if (seen == 0) return rules_in_transit(line, item);
    item->candidates[0].certain = seen == 1u && rules_sides_of(reads, item->candidates[0].refs[0]) == 1u ? 1u : 0u;
    return true;
}

static bool rules_cash_side(const rules_inputs *reads, const books_bankbook_line_set *line, uint32_t mine,
                            uint32_t entry) {
    const money_ledger_shared_record *record = rules_entry(reads, entry);
    if (record == NULL || record->kind != LEDGER_SHARED_KIND_TRANSFER) return false;
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return false;
    if (rules_day_gap(record->night, line->booked_day) > RULES_NEAR_DAYS) return false;
    if (rules_settled(reads, BOOKS_MEMBER_CASH, entry)) return false;
    return rules_open(reads, BOOKS_MEMBER_CASH, entry) == -rules_open(reads, BOOKS_MEMBER_LINE, mine);
}

static bool rules_cash_movement(const rules_inputs *reads, const books_bankbook_line_set *line, rules_item *item) {
    rules_candidate found = rules_candidate_of(RULES_CASH_MOVEMENT, BOOKS_MEMBER_CASH);
    uint32_t seen = 0, used = rules_entries_used(reads);
    for (uint32_t entry = 1; entry <= used; entry++) {
        if (!rules_cash_side(reads, line, item->item, entry)) continue;
        found.refs[0] = entry;
        found.ref_count = 1;
        rules_keep(item, &found, &seen);
    }
    rules_settle_certainty(item, seen);
    return seen > 0;
}

static bool rules_fee_row(const rules_inputs *reads, const books_bankbook_line_set *line, rules_item *item) {
    int64_t open = rules_open(reads, BOOKS_MEMBER_LINE, item->item);
    rules_candidate found = rules_candidate_of(RULES_FEE_ROW, BOOKS_MEMBER_REASON);
    uint32_t seen = 0;
    bool fee_kind = line->kind == RULES_KIND_FEE;
    if (open >= 0) return false;
    if (!fee_kind && open < -RULES_FEE_ROW_CENTS) return false;
    if (!fee_kind && !rules_names_a_fee(bankbook_text(reads->book, item->item, BOOKS_TEXT_REFERENCE))) return false;
    found.reason = BOOKS_REASON_FEE;
    found.certain = fee_kind ? 1u : 0u;
    rules_keep(item, &found, &seen);
    return true;
}

static bool rules_card_settlement(const rules_inputs *reads, const books_bankbook_line_set *line, rules_item *item) {
    const books_bankbook_account_set *account = bankbook_account(reads->book, line->account);
    rules_candidate found = rules_candidate_of(RULES_CARD_SETTLEMENT, BOOKS_MEMBER_REASON);
    uint32_t seen = 0;
    if (account == NULL || account->kind != BOOKS_ACCOUNT_ACQUIRER_WALLET) return false;
    if (line->kind != RULES_KIND_CARD_SETTLEMENT || rules_open(reads, BOOKS_MEMBER_LINE, item->item) <= 0) return false;
    found.reason = BOOKS_REASON_CARD_INCOME;
    found.night = rules_day_before(line->booked_day);
    if ((line->flags & BOOKS_LINE_AGGREGATE) != 0 && line->value_day != 0) found.night = line->value_day;
    found.certain = 1;
    rules_keep(item, &found, &seen);
    return true;
}

bool rules_bank_rules(const rules_inputs *reads, rules_item *item) {
    const books_bankbook_line_set *line = rules_line(reads, item->item);
    if (line == NULL) return false;
    if (rules_own_transfer(reads, line, item) || rules_cash_movement(reads, line, item)) return true;
    return rules_fee_row(reads, line, item) || rules_card_settlement(reads, line, item);
}
