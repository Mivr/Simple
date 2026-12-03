#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_part.h"

static ev_bytes bankbook_text_bytes(const char *text, uint8_t length, uint32_t most) {
    ev_bytes bytes = {.bytes = (const unsigned char *)text, .len = length < most ? length : most};
    return bytes;
}

void bankbook_texts_of_put(const books_line_put *put, books_bankbook_line_set *line, ev_bytes *texts) {
    line->kind = put->kind;
    line->booked_day = put->booked_day;
    line->value_day = put->value_day;
    line->amount_cents = put->amount_cents;
    line->balance_cents = put->balance_cents;
    memcpy(line->bank_ref, put->bank_ref, sizeof line->bank_ref);
    line->rows = put->rows;
    line->flags = put->flags;
    line->name_len = put->name_len;
    line->reference_len = put->reference_len;
    line->party_account_len = put->party_account_len;
    line->seq = put->seq;
    line->subtype = put->subtype;
    texts[0] = bankbook_text_bytes(put->name, put->name_len, BOOKS_NAME_MAX);
    texts[1] = bankbook_text_bytes(put->reference, put->reference_len, BOOKS_REFERENCE_MAX);
    texts[2] = bankbook_text_bytes(put->party_account, put->party_account_len, BOOKS_PARTY_ACCOUNT_MAX);
}

static uint8_t bankbook_statement_of_line(const bankbook_book *book, const books_bankbook_line_set *line) {
    const books_bankbook_statement_set *statement = bankbook_statement(book, line->statement);
    if (statement == NULL || statement->account != line->account) return BOOKS_BANKBOOK_REJECT_UNKNOWN;
    if (statement->void_reason != 0u) return BOOKS_BANKBOOK_REJECT_VOIDED;
    if (line->booked_day < statement->from_day || line->booked_day > statement->to_day) {
        return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    }
    return BANKBOOK_VALID;
}

static bool bankbook_value_day_ok(const books_bankbook_line_set *line) {
    int64_t apart;
    if (line->value_day == 0) return true;
    if (!bankbook_day_ok(line->value_day)) return false;
    apart = (int64_t)line->value_day - line->booked_day;
    return apart <= BANKBOOK_VALUE_DAYS_MAX && apart >= -(int64_t)BANKBOOK_VALUE_DAYS_MAX;
}

static bool bankbook_amounts_ok(const books_bankbook_line_set *line) {
    if (line->amount_cents == 0 || !bankbook_within(line->amount_cents, BOOKS_AMOUNT_MAX_CENTS)) return false;
    return line->balance_cents == BANKBOOK_NO_BALANCE || bankbook_within(line->balance_cents, BANKBOOK_BALANCE_MAX_CENTS);
}

static bool bankbook_active_for(const bankbook_book *book, const books_bankbook_line_set *line) {
    const books_bankbook_account_set *account = bankbook_account(book, line->account);
    return account != NULL && bankbook_active_on(account, line->booked_day);
}

static bool bankbook_same_ref(const books_bankbook_line_set *held, const books_bankbook_line_set *given) {
    bool held_aggregate = (held->flags & BOOKS_LINE_AGGREGATE) != 0u;
    bool given_aggregate = (given->flags & BOOKS_LINE_AGGREGATE) != 0u;
    if (held->account != given->account || held_aggregate != given_aggregate) return false;
    return memcmp(held->bank_ref, given->bank_ref, sizeof held->bank_ref) == 0;
}

static const books_bankbook_line_set *bankbook_known_line(const bankbook_book *book, const bankbook_candidate *candidate) {
    const books_bankbook_line_set *line = candidate->line;
    uint32_t held = bankbook_line_by_ref(book, line->account, line->bank_ref, (line->flags & BOOKS_LINE_AGGREGATE) != 0u);
    if (held != 0u) return bankbook_line_of(book, held);
    for (uint32_t place = 0; place < candidate->batch->made_count && place < BOOKS_SUBMIT_LINES_MAX; place++) {
        if (bankbook_same_ref(&candidate->batch->made[place], line)) return &candidate->batch->made[place];
    }
    return NULL;
}

static uint8_t bankbook_known_problem(const bankbook_book *book, const bankbook_candidate *candidate, uint32_t *held) {
    const books_bankbook_line_set *known = bankbook_known_line(book, candidate);
    if (known == NULL) return BANKBOOK_VALID;
    *held = known->line;
    return bankbook_same_content(known, candidate->line) ? BANKBOOK_NOTHING : BOOKS_BANKBOOK_REJECT_CHANGED;
}

static uint8_t bankbook_room_problem(const bankbook_book *book, const bankbook_candidate *candidate) {
    uint64_t used = (uint64_t)bankbook_pool_used(book) + candidate->batch->made_bytes;
    uint64_t free_bytes = used < BANKBOOK_POOL_BYTES ? BANKBOOK_POOL_BYTES - used : 0u;
    if ((uint64_t)bankbook_lines_used(book) + candidate->batch->made_count >= BOOKS_LINES_MAX) {
        return BOOKS_BANKBOOK_REJECT_FULL;
    }
    return free_bytes < candidate->declared ? BOOKS_BANKBOOK_REJECT_TEXTS_FULL : BANKBOOK_VALID;
}

uint8_t bankbook_line_standing(const bankbook_book *book, const bankbook_candidate *candidate, uint32_t *held) {
    const books_bankbook_line_set *line = candidate->line;
    uint8_t problem = bankbook_line_problem(line);
    if (problem == BANKBOOK_VALID) problem = bankbook_statement_of_line(book, line);
    if (problem != BANKBOOK_VALID) return problem;
    if (!bankbook_value_day_ok(line)) return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    if (!bankbook_amounts_ok(line)) return BOOKS_BANKBOOK_REJECT_BAD_AMOUNT;
    if (!bankbook_active_for(book, line)) return BOOKS_BANKBOOK_REJECT_NOT_ACTIVE;
    problem = bankbook_known_problem(book, candidate, held);
    if (problem != BANKBOOK_VALID) return problem;
    if (bankbook_month_closed(book, line->booked_day)) return BOOKS_BANKBOOK_REJECT_CLOSED;
    return bankbook_room_problem(book, candidate);
}
