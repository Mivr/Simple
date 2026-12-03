#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_glue.h"

static const uint8_t bankbook_text_most[BANKBOOK_TEXTS] = {BOOKS_NAME_MAX, BOOKS_REFERENCE_MAX,
                                                           BOOKS_PARTY_ACCOUNT_MAX};

static uint8_t *bankbook_field_length(books_bankbook_line_set *line, uint8_t field) {
    if (field == BOOKS_TEXT_NAME) return &line->name_len;
    return field == BOOKS_TEXT_REFERENCE ? &line->reference_len : &line->party_account_len;
}

static bool bankbook_text_fits(const bankbook_book *state, const books_bankbook_text_set *event, ev_bytes tail) {
    if (event->line == 0u || event->line > bankbook_lines_used(state)) return false;
    if (event->field < BOOKS_TEXT_NAME || event->field > BOOKS_TEXT_PARTY_ACCOUNT) return false;
    if (event->text_bytes == 0u || event->text_bytes != tail.len) return false;
    return event->text_bytes <= bankbook_text_most[event->field - 1u];
}

static void bankbook_text_refused(bankbook_book *state) {
    state->n_refused = bankbook_count_up(state->n_refused);
}

static void bankbook_store_text(bankbook_book *state, bankbook_line *record, uint8_t field, ev_bytes tail) {
    uint8_t bit = (uint8_t)(1u << (field - 1u));
    record->text_at[field - 1u] = bankbook_pool_used(state);
    memcpy(state->pool + record->text_at[field - 1u], tail.bytes, tail.len);
    state->pool_used = record->text_at[field - 1u] + tail.len;
    *bankbook_field_length(&record->line, field) = (uint8_t)tail.len;
    record->line.text_missing = (uint8_t)(record->line.text_missing & ~bit);
}

void bankbook_book_on_text_set(bankbook_book *state, const ev_head *head, const books_bankbook_text_set *event,
                               ev_bytes tail) {
    bankbook_line *record;
    uint8_t bit, *length;
    (void)head;
    if (!bankbook_text_fits(state, event, tail)) {
        bankbook_text_refused(state);
        return;
    }
    record = &state->lines[event->line - 1u];
    bit = (uint8_t)(1u << (event->field - 1u));
    length = bankbook_field_length(&record->line, event->field);
    if ((record->line.text_missing & bit) == 0u || BANKBOOK_POOL_BYTES - bankbook_pool_used(state) < tail.len) {
        if ((record->line.text_missing & bit) != 0u || *length == 0u) bankbook_text_refused(state);
        return;
    }
    bankbook_store_text(state, record, event->field, tail);
}

static void bankbook_void_line(books_bankbook_line_set *line, uint8_t reason) {
    if (line->void_reason == 0u) line->void_reason = reason;
}

static void bankbook_void_statement(bankbook_book *state, uint32_t statement, uint8_t reason) {
    uint32_t used = bankbook_lines_used(state);
    if (statement == 0u || statement > bankbook_statements_used(state)) return;
    if (state->statements[statement - 1u].void_reason == 0u) state->statements[statement - 1u].void_reason = reason;
    for (uint32_t place = 0; place < used; place++) {
        if (state->lines[place].line.statement == statement) bankbook_void_line(&state->lines[place].line, reason);
    }
}

void bankbook_book_on_voided(bankbook_book *state, const ev_head *head, const books_bankbook_voided *event) {
    (void)head;
    if (event->what == BOOKS_VOID_LINE && event->target != 0u && event->target <= bankbook_lines_used(state)) {
        bankbook_void_line(&state->lines[event->target - 1u].line, event->reason);
    } else if (event->what == BOOKS_VOID_STATEMENT) {
        bankbook_void_statement(state, event->target, event->reason);
    }
}
