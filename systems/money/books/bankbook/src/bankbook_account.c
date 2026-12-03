#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_glue.h"

static void bankbook_copy_label(books_bankbook_account_set *command, const books_set_account *request) {
    memcpy(command->label, request->label, sizeof command->label);
    command->label_len = request->label_len;
}

static void bankbook_copy_iban(books_bankbook_account_set *command, const books_set_account *request) {
    memcpy(command->iban, request->iban, sizeof command->iban);
    command->iban_len = request->iban_len;
}

static books_bankbook_account_set bankbook_added(const books_set_account *request) {
    books_bankbook_account_set command;
    memset(&command, 0, sizeof command);
    command.kind = request->kind;
    command.currency = request->currency;
    command.opened_day = request->opened_day;
    command.closed_day = request->closed_day;
    command.reserved = request->reserved;
    memcpy(command.reserved2, request->reserved2, sizeof command.reserved2);
    bankbook_copy_iban(&command, request);
    bankbook_copy_label(&command, request);
    return command;
}

static void bankbook_copy_fixed(books_bankbook_account_set *command, const books_set_account *request) {
    if (request->kind != 0u) command->kind = request->kind;
    if (request->currency != 0u) command->currency = request->currency;
    if (request->iban_len != 0u) bankbook_copy_iban(command, request);
    command->reserved = request->reserved;
    memcpy(command->reserved2, request->reserved2, sizeof command->reserved2);
}

static books_bankbook_account_set bankbook_changed(const books_bankbook_account_set *held,
                                                   const books_set_account *request) {
    books_bankbook_account_set command = *held;
    bankbook_copy_fixed(&command, request);
    if ((request->given & BOOKS_ACCOUNT_GIVEN_LABEL) != 0u) bankbook_copy_label(&command, request);
    if ((request->given & BOOKS_ACCOUNT_GIVEN_OPENED) != 0u) command.opened_day = request->opened_day;
    if ((request->given & BOOKS_ACCOUNT_GIVEN_CLOSED) != 0u) command.closed_day = request->closed_day;
    return command;
}

static bool bankbook_fixed_differ(const books_bankbook_account_set *held, const books_bankbook_account_set *command) {
    if (held->kind != command->kind || held->currency != command->currency) return true;
    return held->iban_len != command->iban_len || memcmp(held->iban, command->iban, sizeof held->iban) != 0;
}

static bool bankbook_statements_inside(const bankbook_book *book, const books_bankbook_account_set *command) {
    uint32_t used = bankbook_statements_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_statement_set *statement = &book->statements[place];
        if (statement->account != command->account) continue;
        if (!bankbook_active_on(command, statement->from_day) || !bankbook_active_on(command, statement->to_day)) {
            return false;
        }
    }
    return true;
}

static bool bankbook_lines_inside(const bankbook_book *book, const books_bankbook_account_set *command) {
    uint32_t used = bankbook_lines_used(book);
    for (uint32_t place = 0; place < used; place++) {
        const books_bankbook_line_set *line = &book->lines[place].line;
        if (line->account == command->account && !bankbook_active_on(command, line->booked_day)) return false;
    }
    return true;
}

static uint8_t bankbook_label_owner(const bankbook_book *book, const books_bankbook_account_set *command) {
    core_str_t label = {command->label, command->label_len};
    return bankbook_account_by_label(book, label);
}

static uint8_t bankbook_update_problem(const bankbook_book *book, const books_bankbook_account_set *held,
                                       const books_bankbook_account_set *command) {
    uint8_t owner = bankbook_label_owner(book, command);
    if (bankbook_fixed_differ(held, command)) return BOOKS_BANKBOOK_REJECT_FIXED;
    if (!bankbook_statements_inside(book, command) || !bankbook_lines_inside(book, command)) {
        return BOOKS_BANKBOOK_REJECT_HAS_LINES;
    }
    if (memcmp(held, command, sizeof *held) == 0) return BANKBOOK_NOTHING;
    if (owner != 0u && owner != command->account) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    return BANKBOOK_VALID;
}

static uint8_t bankbook_addition_problem(const bankbook_book *book, const books_bankbook_account_set *command) {
    if (bankbook_accounts_used(book) >= BOOKS_ACCOUNTS_MAX) return BOOKS_BANKBOOK_REJECT_FULL;
    if (bankbook_label_owner(book, command) != 0u) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    return BANKBOOK_VALID;
}

static uint8_t bankbook_account_standing(const bankbook_book *book, const books_bankbook_account_set *held,
                                         const books_bankbook_account_set *command) {
    uint8_t problem = bankbook_account_problem(command);
    if (problem != BANKBOOK_VALID) return problem;
    if (held != NULL) return bankbook_update_problem(book, held, command);
    return bankbook_addition_problem(book, command);
}

static void bankbook_account_refused(const bankbook_reply *reply, const books_set_account *request,
                                     const books_bankbook_account_set *command, uint8_t problem) {
    books_bankbook_rejected rejected = {.subject = request->account, .request = BOOKS_REQUEST_SET_ACCOUNT,
                                        .reason = problem};
    books_answered answered = bankbook_answered_of(reply->call, BOOKS_OUTCOME_REFUSED, problem);
    answered.account = request->account;
    answered.subject = request->account;
    answered.added = (uint8_t)(request->account == 0u ? 1u : 0u);
    if (problem == BOOKS_BANKBOOK_REJECT_HAS_LINES) {
        answered.from_day = bankbook_day_or_zero(bankbook_first_outside(reply->book, command));
    }
    if (bankbook_refuse(reply, &rejected)) (void)bankbook_answer_lines(reply, &answered);
}

static void bankbook_account_done(const bankbook_reply *reply, const books_set_account *request,
                                  books_bankbook_account_set *command, uint8_t problem) {
    uint8_t outcome = problem == BANKBOOK_NOTHING ? BOOKS_OUTCOME_UNCHANGED : BOOKS_OUTCOME_DONE;
    books_answered answered = bankbook_answered_of(reply->call, outcome, 0);
    if (request->account == 0u) command->account = (uint8_t)(bankbook_accounts_used(reply->book) + 1u);
    answered.account = command->account;
    answered.subject = command->account;
    answered.added = (uint8_t)(request->account == 0u ? 1u : 0u);
    if (outcome == BOOKS_OUTCOME_DONE && !bankbook_emit_account_set(reply->out, command)) return;
    (void)bankbook_answer_lines(reply, &answered);
}

static void bankbook_set_account(const bankbook_reply *reply, const books_set_account *event) {
    const books_bankbook_account_set *held = event->account == 0u ? NULL : bankbook_account(reply->book, event->account);
    books_bankbook_account_set command = held == NULL ? bankbook_added(event) : bankbook_changed(held, event);
    uint8_t problem = BOOKS_BANKBOOK_REJECT_UNKNOWN;
    command.account = event->account;
    if (event->account == 0u || held != NULL) problem = bankbook_account_standing(reply->book, held, &command);
    if (problem == BANKBOOK_VALID || problem == BANKBOOK_NOTHING) {
        bankbook_account_done(reply, event, &command, problem);
        return;
    }
    bankbook_account_refused(reply, event, &command, problem);
}

void bankbook_on_set_account(const ev_view *view, const ev_head *head, const books_set_account *event, ev_out *out) {
    bankbook_reply reply = {.book = bankbook_read_book(view), .call = &event->call, .out = out};
    (void)head;
    if (!bankbook_call_holds(&event->call) || event->account > BOOKS_ACCOUNTS_MAX) return;
    if (reply.book == NULL) {
        bankbook_answer_broken(&reply);
        return;
    }
    bankbook_set_account(&reply, event);
}
