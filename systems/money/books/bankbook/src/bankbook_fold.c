#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_glue.h"

static void bankbook_count_rejected(bankbook_book *state) {
    state->n_rejected = bankbook_count_up(state->n_rejected);
}

void bankbook_book_on_account_set(bankbook_book *state, const ev_head *head, const books_bankbook_account_set *event) {
    uint32_t used = bankbook_accounts_used(state);
    (void)head;
    if (event->account == 0u || event->account > used + 1u || event->account > BOOKS_ACCOUNTS_MAX) {
        bankbook_count_rejected(state);
        return;
    }
    state->accounts[event->account - 1u] = *event;
    if (event->account == used + 1u) state->n_accounts = used + 1u;
}

void bankbook_book_on_statement_set(bankbook_book *state, const ev_head *head,
                                    const books_bankbook_statement_set *event) {
    uint32_t used = bankbook_statements_used(state);
    (void)head;
    if (event->statement == 0u || event->statement > used + 1u || event->statement > BOOKS_STATEMENTS_MAX) {
        bankbook_count_rejected(state);
        return;
    }
    if (event->statement <= used) {
        state->statements[event->statement - 1u].file = event->file;
        return;
    }
    state->statements[used] = *event;
    state->n_statements = used + 1u;
}

static uint8_t *bankbook_held_length(books_bankbook_line_set *line, uint32_t place) {
    if (place == 0u) return &line->name_len;
    return place == 1u ? &line->reference_len : &line->party_account_len;
}

static void bankbook_drop_texts(bankbook_book *state, books_bankbook_line_set *line) {
    for (uint32_t place = 0; place < BANKBOOK_TEXTS; place++) {
        uint8_t *length = bankbook_held_length(line, place);
        if (*length != 0u) line->text_missing |= (uint8_t)(1u << place);
        *length = 0;
    }
    state->n_refused = bankbook_count_up(state->n_refused);
}

static void bankbook_place_texts(bankbook_book *state, bankbook_line *record, ev_bytes tail) {
    uint32_t total = bankbook_texts_of(&record->line), consumed = 0;
    if (tail.len != total || BANKBOOK_POOL_BYTES - bankbook_pool_used(state) < total) {
        bankbook_drop_texts(state, &record->line);
        return;
    }
    for (uint32_t place = 0; place < BANKBOOK_TEXTS; place++) {
        uint8_t *length = bankbook_held_length(&record->line, place);
        uint32_t bytes = *length;
        if ((record->line.text_missing & (1u << place)) != 0u) *length = 0;
        if (*length != 0u) {
            record->text_at[place] = bankbook_pool_used(state);
            memcpy(state->pool + record->text_at[place], tail.bytes + consumed, bytes);
            state->pool_used = record->text_at[place] + bytes;
        }
        consumed += bytes;
    }
}

void bankbook_book_on_line_set(bankbook_book *state, const ev_head *head, const books_bankbook_line_set *event,
                               ev_bytes tail) {
    uint32_t used = bankbook_lines_used(state);
    bankbook_line *record;
    (void)head;
    if (event->line != 0u && event->line <= used) return;
    if (event->line != used + 1u || event->line > BOOKS_LINES_MAX) {
        bankbook_count_rejected(state);
        return;
    }
    record = &state->lines[used];
    memset(record, 0, sizeof *record);
    record->line = *event;
    bankbook_place_texts(state, record, tail);
    state->n_lines = used + 1u;
}

void bankbook_book_on_rejected(bankbook_book *state, const ev_head *head, const books_bankbook_rejected *event) {
    (void)head;
    (void)event;
    bankbook_count_rejected(state);
}
