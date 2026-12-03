#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

static uint32_t clamp(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t monthcheck_accounts_used(const monthcheck_bank *bank) {
    return clamp(bank->n_accounts, MONTHCHECK_ACCOUNTS_CAP);
}

uint32_t monthcheck_statements_used(const monthcheck_bank *bank) {
    return clamp(bank->n_statements, MONTHCHECK_STATEMENTS_CAP);
}

uint32_t monthcheck_lines_used(const monthcheck_bank *bank) {
    return clamp(bank->n_lines, MONTHCHECK_LINES_CAP);
}

const monthcheck_account *monthcheck_account_of(const monthcheck_bank *bank, uint32_t account) {
    if (bank == NULL || account == 0 || account > monthcheck_accounts_used(bank)) return NULL;
    return &bank->accounts[account - 1u];
}

static void count_rejected(monthcheck_bank *state) {
    if (state->n_rejected < UINT32_MAX) state->n_rejected++;
}

void monthcheck_bank_on_account_set(monthcheck_bank *state, const ev_head *head,
                                    const books_bankbook_account_set *event) {
    uint32_t used = monthcheck_accounts_used(state);
    (void)head;
    if (event->account == 0 || event->account > used + 1u || event->account > MONTHCHECK_ACCOUNTS_CAP) {
        count_rejected(state);
        return;
    }
    state->accounts[event->account - 1u] = (monthcheck_account){
        .opened_day = event->opened_day, .closed_day = event->closed_day, .currency = event->currency};
    if (event->account == used + 1u) state->n_accounts = used + 1u;
}

void monthcheck_bank_on_statement_set(monthcheck_bank *state, const ev_head *head,
                                      const books_bankbook_statement_set *event) {
    uint32_t used = monthcheck_statements_used(state);
    (void)head;
    if (event->statement == 0 || event->statement > used + 1u || event->statement > MONTHCHECK_STATEMENTS_CAP) {
        count_rejected(state);
        return;
    }
    if (event->statement <= used) {
        state->statements[event->statement - 1u].file = event->file;
        return;
    }
    state->statements[used] = (monthcheck_statement){
        .opening_cents = event->opening_cents, .closing_cents = event->closing_cents, .from_day = event->from_day,
        .to_day = event->to_day, .file = event->file, .n_lines = event->n_lines, .account = event->account,
        .void_reason = event->void_reason};
    state->n_statements = used + 1u;
}

void monthcheck_bank_on_line_set(monthcheck_bank *state, const ev_head *head, const books_bankbook_line_set *event) {
    uint32_t used = monthcheck_lines_used(state);
    (void)head;
    if (event->line != 0 && event->line <= used) return;
    if (event->line != used + 1u || event->line > MONTHCHECK_LINES_CAP) {
        count_rejected(state);
        return;
    }
    state->lines[used] = (monthcheck_line){.amount_cents = event->amount_cents, .booked_day = event->booked_day,
                                           .statement = event->statement, .account = event->account,
                                           .void_reason = event->void_reason};
    state->n_lines = used + 1u;
}

static void void_line(monthcheck_line *line, uint8_t reason) {
    if (line->void_reason == 0) line->void_reason = reason;
}

static void void_statement(monthcheck_bank *state, uint32_t statement, uint8_t reason) {
    uint32_t used = monthcheck_lines_used(state);
    if (statement == 0 || statement > monthcheck_statements_used(state)) return;
    if (state->statements[statement - 1u].void_reason == 0) state->statements[statement - 1u].void_reason = reason;
    for (uint32_t position = 0; position < used; position++) {
        if (state->lines[position].statement == statement) void_line(&state->lines[position], reason);
    }
}

void monthcheck_bank_on_voided(monthcheck_bank *state, const ev_head *head, const books_bankbook_voided *event) {
    (void)head;
    if (event->what == BOOKS_VOID_LINE && event->target != 0 && event->target <= monthcheck_lines_used(state)) {
        void_line(&state->lines[event->target - 1u], event->reason);
    } else if (event->what == BOOKS_VOID_STATEMENT && event->target <= UINT16_MAX) {
        void_statement(state, event->target, event->reason);
    }
}
