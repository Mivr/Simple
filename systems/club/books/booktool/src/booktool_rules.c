#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/src/booktool_match.h"

enum { FOLDED_BYTES = 2, CYRILLIC_LEAD = 0xD0, CYRILLIC_NEXT = 0xD1, CASE_STEP = 0x20 };

static const char *const fee_words[] = {"fee", "\xD1\x82\xD0\xB0\xD0\xBA\xD1\x81\xD0\xB0",
                                        "\xD0\xBA\xD0\xBE\xD0\xBC\xD0\xB8\xD1\x81\xD0\xB8\xD0\xBE\xD0\xBD"};

static booktool_candidate_t candidate_of(uint8_t rule, uint8_t kind) {
    booktool_candidate_t made;
    memset(&made, 0, sizeof made);
    made.rule = rule;
    made.kind = kind;
    return made;
}

static void keep(booktool_item_t *item, const booktool_candidate_t *found, size_t *seen) {
    if (item->n_candidates < BOOKTOOL_CANDIDATES_MAX) item->candidates[item->n_candidates++] = *found;
    (*seen)++;
}

static void settle_certainty(booktool_item_t *item, size_t seen) {
    size_t position;
    for (position = 0; position < item->n_candidates; position++) item->candidates[position].certain = seen == 1;
}

static int32_t day_gap(int32_t first, int32_t second) {
    return first > second ? first - second : second - first;
}

static bool other_side(const booktool_run_t *run, const bankbook_line_t *line, uint32_t other) {
    const bankbook_line_t *held = bankbook_line(run->book, other);
    if (held == NULL || held->account == line->account || held->void_reason != 0) return false;
    if (day_gap(held->booked_day, line->booked_day) > BOOKTOOL_NEAR_DAYS) return false;
    if (booktool_settled(run, RECON_LINE, other)) return false;
    return booktool_open(run, RECON_LINE, other) == -booktool_open(run, RECON_LINE, line->line);
}

static bool in_transit_kind(const bankbook_line_t *line) {
    return line->kind == BANKBOOK_KIND_OWN_TRANSFER || line->kind == BANKBOOK_KIND_PAYOUT ||
           line->kind == BANKBOOK_KIND_CASH_DEPOSIT;
}

static size_t sides_of(const booktool_run_t *run, const bankbook_line_t *line) {
    size_t seen = 0;
    uint32_t other;
    for (other = 1; other <= run->book->n_lines && other <= BANKBOOK_LINES_CAP; other++) {
        if (other_side(run, line, other)) seen++;
    }
    return seen;
}

static bool only_pair(const booktool_run_t *run, const booktool_item_t *item, size_t seen) {
    const bankbook_line_t *other;
    if (seen != 1) return false;
    other = bankbook_line(run->book, item->candidates[0].refs[0]);
    return other != NULL && sides_of(run, other) == 1;
}

static bool own_transfer(const booktool_run_t *run, const bankbook_line_t *line, booktool_item_t *item) {
    booktool_candidate_t found = candidate_of(1, RECON_LINE);
    size_t seen = 0;
    uint32_t other;
    for (other = 1; other <= run->book->n_lines && other <= BANKBOOK_LINES_CAP; other++) {
        if (!other_side(run, line, other)) continue;
        found.refs[0] = other;
        found.n_refs = 1;
        keep(item, &found, &seen);
    }
    if (seen > 0) item->candidates[0].certain = only_pair(run, item, seen);
    if (seen > 0 || !in_transit_kind(line)) return seen > 0;
    if (line->booked_day < eutime_month_next(eutime_month_first(line->booked_day)) - BOOKTOOL_NEAR_DAYS) return false;
    found = candidate_of(1, RECON_REASON);
    found.reason = RECON_REASON_OWN_TRANSFER;
    found.transit = true;
    keep(item, &found, &seen);
    return true;
}

static bool cash_side(const booktool_run_t *run, const bankbook_line_t *line, uint32_t entry) {
    const ledger_record_t *record = ledger_entry(run->ledger, entry);
    if (record == NULL || record->kind != LEDGER_KIND_TRANSFER || (record->flags & LEDGER_FLAG_VOIDED) != 0) {
        return false;
    }
    if (day_gap(record->night, line->booked_day) > BOOKTOOL_NEAR_DAYS) return false;
    if (booktool_settled(run, RECON_CASH, entry)) return false;
    return booktool_open(run, RECON_CASH, entry) == -booktool_open(run, RECON_LINE, line->line);
}

static bool cash_movement(const booktool_run_t *run, const bankbook_line_t *line, booktool_item_t *item) {
    booktool_candidate_t found = candidate_of(2, RECON_CASH);
    size_t seen = 0;
    uint32_t entry;
    if (run->ledger == NULL) return false;
    for (entry = 1; entry <= run->ledger->n_entries && entry <= LEDGER_ENTRIES_CAP; entry++) {
        if (!cash_side(run, line, entry)) continue;
        found.refs[0] = entry;
        found.n_refs = 1;
        keep(item, &found, &seen);
    }
    settle_certainty(item, seen);
    return seen > 0;
}

static size_t fold_at(core_str_t text, size_t at, unsigned char folded[FOLDED_BYTES]) {
    unsigned char byte = (unsigned char)text.ptr[at], second;
    folded[0] = byte >= 'A' && byte <= 'Z' ? (unsigned char)(byte + CASE_STEP) : byte;
    if (byte != CYRILLIC_LEAD || at + 1u >= text.len) return 1;
    second = (unsigned char)text.ptr[at + 1u];
    folded[1] = second;
    if (second >= 0x90 && second <= 0x9F) folded[1] = (unsigned char)(second + CASE_STEP);
    if (second >= 0xA0 && second <= 0xAF) {
        folded[0] = CYRILLIC_NEXT;
        folded[1] = (unsigned char)(second - CASE_STEP);
    }
    return FOLDED_BYTES;
}

static bool folded_at(core_str_t text, size_t at, core_str_t needle) {
    unsigned char folded[FOLDED_BYTES];
    size_t matched = 0, step, byte;
    while (matched < needle.len) {
        if (at >= text.len) return false;
        step = fold_at(text, at, folded);
        for (byte = 0; byte < step; byte++) {
            if (matched >= needle.len || folded[byte] != (unsigned char)needle.ptr[matched]) return false;
            matched++;
        }
        at += step;
    }
    return true;
}

static bool names_a_fee(core_str_t reference) {
    size_t word, at;
    for (word = 0; word < sizeof fee_words / sizeof fee_words[0]; word++) {
        for (at = 0; at < reference.len; at++) {
            if (folded_at(reference, at, core_str_from_cstr(fee_words[word]))) return true;
        }
    }
    return false;
}

static bool fee_row(const booktool_run_t *run, const bankbook_line_t *line, booktool_item_t *item) {
    int64_t open = booktool_open(run, RECON_LINE, line->line);
    booktool_candidate_t found = candidate_of(3, RECON_REASON);
    size_t seen = 0;
    bool fee_kind = line->kind == BANKBOOK_KIND_FEE;
    if (open >= 0) return false;
    if (!fee_kind && (open < -BOOKTOOL_FEE_ROW_CENTS ||
                      !names_a_fee(bankbook_text(run->book, line->line, BANKBOOK_TEXT_REFERENCE)))) {
        return false;
    }
    found.reason = RECON_REASON_FEE;
    keep(item, &found, &seen);
    item->candidates[0].certain = fee_kind;
    return true;
}

static bool card_settlement(const booktool_run_t *run, const bankbook_line_t *line, booktool_item_t *item) {
    const bankbook_account_t *account = bankbook_account(run->book, line->account);
    booktool_candidate_t found = candidate_of(4, RECON_REASON);
    size_t seen = 0;
    if (account == NULL || account->kind != BANKBOOK_ACCOUNT_ACQUIRER_WALLET) return false;
    if (line->kind != BANKBOOK_KIND_CARD_SETTLEMENT || booktool_open(run, RECON_LINE, line->line) <= 0) return false;
    found.reason = RECON_REASON_CARD_INCOME;
    found.night = line->booked_day - 1;
    if ((line->flags & BANKBOOK_LINE_AGGREGATE) != 0 && line->value_day != 0) found.night = line->value_day;
    found.certain = true;
    keep(item, &found, &seen);
    return true;
}

bool booktool_bank_rules(const booktool_run_t *run, booktool_item_t *item) {
    const bankbook_line_t *line = bankbook_line(run->book, item->item);
    if (line == NULL) return false;
    if (own_transfer(run, line, item) || cash_movement(run, line, item)) return true;
    return fee_row(run, line, item) || card_settlement(run, line, item);
}

bool booktool_find_candidates(const booktool_run_t *run, booktool_item_t *item) {
    item->n_candidates = 0;
    if (item->source == BOOKTOOL_FROM_CASH) return booktool_cash_rules(run, item);
    return booktool_bank_rules(run, item) || booktool_invoice_rules(run, item);
}

bool booktool_item_certain(const booktool_item_t *item) {
    size_t position;
    for (position = 0; position < item->n_candidates; position++) {
        if (item->candidates[position].certain) return true;
    }
    return false;
}
