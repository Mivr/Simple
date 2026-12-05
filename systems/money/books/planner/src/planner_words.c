#include <string.h>

#include "systems/money/books/planner/src/planner_part.h"

enum {
    PLANNER_REF_MASK = 0x3FFF,
    PLANNER_CODE_SHIFT = 14,
    PLANNER_CODE_MASK = 0x7,
    PLANNER_OTHER_SHIFT = 17,
    PLANNER_MADE_MATCH_MASK = 0x7FFF,
    PLANNER_MADE_NOTE_SHIFT = 15,
    PLANNER_MADE_MEMBER_SHIFT = 18,
    PLANNER_MADE_CODE_SHIFT = 23,
    PLANNER_FAILED_AUX_MASK = 0xFFFF,
    PLANNER_FAILED_MEMBER_SHIFT = 16,
    PLANNER_FAILED_KIND_SHIFT = 21,
    PLANNER_FIVE_BITS = 0x1F,
    PLANNER_THREE_BITS = 0x7,
    PLANNER_BYTE_MASK = 0xFF,
    PLANNER_NIBBLE_BITS = 4,
    PLANNER_NIBBLE_MASK = 0xF,
    PLANNER_DIGITS_TEN = 10
};

static const uint32_t PLANNER_FAILED_FLAG = 0x80000000u;

static const char planner_hex[] = "0123456789abcdef";

uint8_t planner_code_of(const rules_candidate *candidate) {
    switch (candidate->rule) {
    case RULES_OWN_TRANSFER: return candidate->transit != 0u ? PLANNER_CODE_NONE : PLANNER_CODE_LINE;
    case RULES_CASH_MOVEMENT: return PLANNER_CODE_CASH;
    case RULES_FEE_ROW: return PLANNER_CODE_FEE;
    case RULES_CARD_SETTLEMENT: return PLANNER_CODE_CARD_INCOME;
    case RULES_REQUEST_BY_IBAN: return PLANNER_CODE_REQUEST;
    case RULES_LINKED_INVOICES: return PLANNER_CODE_LINKED;
    case RULES_CASH_ONLY:
        return candidate->reason == BOOKS_REASON_COUNT_DIFFERENCE ? PLANNER_CODE_COUNT_DIFFERENCE : PLANNER_CODE_NONE;
    default: return PLANNER_CODE_NONE;
    }
}

bool planner_item_word(const rules_item *item, uint32_t *word) {
    const rules_candidate *candidate = rules_to_apply(item);
    uint32_t other;
    uint8_t code;
    if (candidate == NULL || word == NULL || item->item == 0u) return false;
    code = planner_code_of(candidate);
    if (code == PLANNER_CODE_NONE) return false;
    other = candidate->ref_count > 0u ? candidate->refs[0] - 1u : 0u;
    *word = ((item->item - 1u) & PLANNER_REF_MASK) | (uint32_t)code << PLANNER_CODE_SHIFT |
            (other & PLANNER_REF_MASK) << PLANNER_OTHER_SHIFT;
    return true;
}

static int32_t planner_card_night(const bankbook_book *book, uint32_t line) {
    const books_bankbook_line_set *held = bankbook_line_of(book, line);
    if (held == NULL) return 0;
    if ((held->flags & BOOKS_LINE_AGGREGATE) != 0u && held->value_day != 0) return held->value_day;
    return held->booked_day > INT32_MIN ? held->booked_day - 1 : INT32_MIN;
}

static void planner_candidate_fill(rules_candidate *candidate, uint8_t code) {
    static const uint8_t rules[] = {RULES_FEE_ROW,     RULES_CARD_SETTLEMENT, RULES_CASH_ONLY,      RULES_OWN_TRANSFER,
                                    RULES_CASH_MOVEMENT, RULES_REQUEST_BY_IBAN, RULES_LINKED_INVOICES};
    static const uint8_t kinds[] = {BOOKS_MEMBER_REASON, BOOKS_MEMBER_REASON,  BOOKS_MEMBER_REASON, BOOKS_MEMBER_LINE,
                                    BOOKS_MEMBER_CASH,   BOOKS_MEMBER_REQUEST, BOOKS_MEMBER_INVOICE};
    static const uint8_t reasons[] = {BOOKS_REASON_FEE, BOOKS_REASON_CARD_INCOME, BOOKS_REASON_COUNT_DIFFERENCE};
    memset(candidate, 0, sizeof *candidate);
    candidate->rule = rules[code];
    candidate->kind = kinds[code];
    candidate->reason = code < PLANNER_CODE_LINE ? reasons[code] : 0u;
    candidate->certain = 1;
}

bool planner_item_of(const bankbook_book *book, uint32_t word, rules_item *item) {
    uint8_t code = (uint8_t)((word >> PLANNER_CODE_SHIFT & PLANNER_CODE_MASK) % PLANNER_CODE_NONE);
    rules_candidate *candidate;
    if (item == NULL) return false;
    memset(item, 0, sizeof *item);
    candidate = &item->candidates[0];
    item->item = (word & PLANNER_REF_MASK) + 1u;
    item->source = code == PLANNER_CODE_COUNT_DIFFERENCE || code == PLANNER_CODE_LINKED ? BOOKS_FROM_CASH : BOOKS_FROM_BANK;
    item->count = 1;
    planner_candidate_fill(candidate, code);
    if (code == PLANNER_CODE_CARD_INCOME) candidate->night = planner_card_night(book, item->item);
    if (code < PLANNER_CODE_LINE || code == PLANNER_CODE_LINKED) return true;
    candidate->refs[0] = (word >> PLANNER_OTHER_SHIFT & PLANNER_REF_MASK) + 1u;
    candidate->ref_count = 1;
    return true;
}

planner_outcome planner_outcome_of(uint32_t word) {
    planner_outcome outcome;
    memset(&outcome, 0, sizeof outcome);
    if ((word & PLANNER_FAILED_FLAG) == 0u) {
        outcome.match = word & PLANNER_MADE_MATCH_MASK;
        outcome.note = (uint8_t)(word >> PLANNER_MADE_NOTE_SHIFT & PLANNER_THREE_BITS);
        outcome.member = (uint8_t)(word >> PLANNER_MADE_MEMBER_SHIFT & PLANNER_FIVE_BITS);
        outcome.code = (uint8_t)(word >> PLANNER_MADE_CODE_SHIFT & PLANNER_BYTE_MASK);
        return outcome;
    }
    outcome.failure = (uint8_t)(word >> PLANNER_FAILED_KIND_SHIFT & PLANNER_FIVE_BITS);
    outcome.member = (uint8_t)(word >> PLANNER_FAILED_MEMBER_SHIFT & PLANNER_FIVE_BITS);
    outcome.aux = word & PLANNER_FAILED_AUX_MASK;
    if (outcome.failure != PLANNER_FAIL_REJECTED) outcome.match = outcome.aux;
    return outcome;
}

uint32_t planner_failed_word(const planner_failure *failure) {
    uint32_t aux = failure->kind == PLANNER_FAIL_REJECTED ? failure->reason : failure->match;
    return PLANNER_FAILED_FLAG | (aux & PLANNER_FAILED_AUX_MASK) |
           (uint32_t)(failure->member & PLANNER_FIVE_BITS) << PLANNER_FAILED_MEMBER_SHIFT |
           (uint32_t)(failure->kind & PLANNER_FIVE_BITS) << PLANNER_FAILED_KIND_SHIFT;
}

uint32_t planner_made_word(const planner_run *run, uint32_t count, uint32_t match) {
    for (uint32_t member = 0; member < count && member < RULES_PLAN_MAX; member++) {
        uint8_t note = run->scratch->notes[member];
        if (note == PLANNER_NOTE_NONE) continue;
        return (match & PLANNER_MADE_MATCH_MASK) | (uint32_t)note << PLANNER_MADE_NOTE_SHIFT |
               (member & PLANNER_FIVE_BITS) << PLANNER_MADE_MEMBER_SHIFT |
               (uint32_t)run->scratch->codes[member] << PLANNER_MADE_CODE_SHIFT;
    }
    return match & PLANNER_MADE_MATCH_MASK;
}

void planner_put_word(char *text, uint32_t word) {
    for (uint32_t digit = 0; digit < PLANNER_WORD_DIGITS; digit++) {
        uint32_t shift = (PLANNER_WORD_DIGITS - 1u - digit) * PLANNER_NIBBLE_BITS;
        text[digit] = planner_hex[word >> shift & PLANNER_NIBBLE_MASK];
    }
}

uint32_t planner_put_notes(const planner_run *run, uint32_t count) {
    uint32_t used = 0;
    for (uint32_t member = 0; member < count && member < RULES_PLAN_MAX; member++) {
        uint32_t word = run->scratch->notes[member] | (uint32_t)run->scratch->codes[member] << PLANNER_NIBBLE_BITS * 2u;
        planner_put_word(run->scratch->text + used, word);
        run->scratch->text[used + PLANNER_WORD_DIGITS] = '\n';
        used += PLANNER_NOTE_LINE_BYTES;
    }
    return used;
}

static bool planner_read_word(const char *text, uint32_t *word) {
    *word = 0;
    for (uint32_t digit = 0; digit < PLANNER_WORD_DIGITS; digit++) {
        char letter = text[digit];
        uint32_t value;
        if (letter >= '0' && letter <= '9') {
            value = (uint32_t)(letter - '0');
        } else if (letter >= 'a' && letter <= 'f') {
            value = (uint32_t)(letter - 'a') + PLANNER_DIGITS_TEN;
        } else {
            return false;
        }
        *word = *word << PLANNER_NIBBLE_BITS | value;
    }
    return true;
}

uint32_t planner_apply_lines(core_str_t tail) {
    if (tail.ptr == NULL) return 0;
    return (uint32_t)(tail.len / PLANNER_APPLY_LINE_BYTES);
}

bool planner_apply_line(core_str_t tail, uint32_t index, uint32_t *item_word, uint32_t *outcome_word) {
    const char *line;
    if (item_word == NULL || outcome_word == NULL || index >= planner_apply_lines(tail)) return false;
    line = tail.ptr + (size_t)index * PLANNER_APPLY_LINE_BYTES;
    if (line[PLANNER_WORD_DIGITS] != ' ' || line[PLANNER_APPLY_LINE_BYTES - 1] != '\n') return false;
    return planner_read_word(line, item_word) && planner_read_word(line + PLANNER_WORD_DIGITS + 1, outcome_word);
}

uint32_t planner_note_lines(core_str_t tail) {
    if (tail.ptr == NULL) return 0;
    return (uint32_t)(tail.len / PLANNER_NOTE_LINE_BYTES);
}

bool planner_note_line(core_str_t tail, uint32_t member, uint8_t *note, uint8_t *code) {
    const char *line;
    uint32_t word = 0;
    if (note == NULL || code == NULL || member >= planner_note_lines(tail)) return false;
    line = tail.ptr + (size_t)member * PLANNER_NOTE_LINE_BYTES;
    if (line[PLANNER_WORD_DIGITS] != '\n' || !planner_read_word(line, &word)) return false;
    *note = (uint8_t)(word & PLANNER_BYTE_MASK);
    *code = (uint8_t)(word >> PLANNER_NIBBLE_BITS * 2u & PLANNER_BYTE_MASK);
    return true;
}
