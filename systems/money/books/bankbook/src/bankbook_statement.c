#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_glue.h"

static books_bankbook_statement_set bankbook_given_statement(const books_submit_statement *request) {
    books_bankbook_statement_set given;
    memset(&given, 0, sizeof given);
    given.statement = request->statement;
    given.account = request->account;
    given.source = request->source;
    given.from_day = request->from_day;
    given.to_day = request->to_day;
    given.file = request->file;
    given.opening_cents = request->opening_cents;
    given.closing_cents = request->closing_cents;
    given.n_lines = request->n_lines;
    given.source_file = request->source_file;
    memcpy(given.checksum, request->checksum, sizeof given.checksum);
    return given;
}

static bool bankbook_same_statement(const books_bankbook_statement_set *held, const books_bankbook_statement_set *given) {
    return held->account == given->account && held->from_day == given->from_day && held->to_day == given->to_day &&
           held->opening_cents == given->opening_cents && held->closing_cents == given->closing_cents &&
           held->n_lines == given->n_lines && memcmp(held->checksum, given->checksum, sizeof held->checksum) == 0;
}

static bool bankbook_same_but_file(const books_bankbook_statement_set *held,
                                   const books_bankbook_statement_set *given) {
    return bankbook_same_statement(held, given) && held->source == given->source &&
           held->source_file == given->source_file;
}

static uint32_t bankbook_equal_held(const bankbook_book *book, const books_bankbook_statement_set *given) {
    uint32_t used = bankbook_statements_used(book);
    for (uint32_t place = 0; place < used; place++) {
        if (bankbook_same_statement(&book->statements[place], given)) return place + 1u;
    }
    return 0;
}

static uint8_t bankbook_days_problem(const books_bankbook_account_set *account,
                                     const books_bankbook_statement_set *given) {
    if (!bankbook_day_ok(given->from_day) || !bankbook_day_ok(given->to_day)) return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    if (given->to_day < given->from_day || given->to_day - given->from_day >= BANKBOOK_RANGE_DAYS_MAX) {
        return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    }
    if (!bankbook_active_on(account, given->from_day) || !bankbook_active_on(account, given->to_day)) {
        return BOOKS_BANKBOOK_REJECT_NOT_ACTIVE;
    }
    if (!bankbook_within(given->opening_cents, BANKBOOK_BALANCE_MAX_CENTS) ||
        !bankbook_within(given->closing_cents, BANKBOOK_BALANCE_MAX_CENTS)) {
        return BOOKS_BANKBOOK_REJECT_BAD_AMOUNT;
    }
    return BANKBOOK_VALID;
}

static uint8_t bankbook_addition_problem(const bankbook_book *book, const books_bankbook_account_set *account,
                                         const books_bankbook_statement_set *given) {
    uint8_t problem = bankbook_days_problem(account, given);
    if (problem != BANKBOOK_VALID) return problem;
    if (bankbook_equal_held(book, given) != 0u) return BANKBOOK_NOTHING;
    if (bankbook_first_closed_month(book, given->from_day, given->to_day) != 0) return BOOKS_BANKBOOK_REJECT_CLOSED;
    if (bankbook_statements_used(book) >= BOOKS_STATEMENTS_MAX) return BOOKS_BANKBOOK_REJECT_FULL;
    return BANKBOOK_VALID;
}

static uint8_t bankbook_statement_standing(const bankbook_book *book, const books_bankbook_statement_set *given) {
    const books_bankbook_account_set *account;
    const books_bankbook_statement_set *held;
    uint8_t problem = bankbook_statement_problem(given);
    if (problem != BANKBOOK_VALID) return problem;
    account = bankbook_account(book, given->account);
    held = bankbook_statement(book, given->statement);
    if (account == NULL || (given->statement != 0u && held == NULL)) return BOOKS_BANKBOOK_REJECT_UNKNOWN;
    if (held == NULL) return bankbook_addition_problem(book, account, given);
    if (!bankbook_same_but_file(held, given)) return BOOKS_BANKBOOK_REJECT_CHANGED;
    return held->file == given->file ? BANKBOOK_NOTHING : BANKBOOK_VALID;
}

static int32_t bankbook_refusal_day(const bankbook_book *book, const books_bankbook_statement_set *given,
                                    uint8_t problem) {
    bankbook_range first = {.account = given->account, .from_day = given->from_day, .to_day = given->from_day};
    bankbook_range last = {.account = given->account, .from_day = given->to_day, .to_day = given->to_day};
    int32_t month = bankbook_first_closed_month(book, given->from_day, given->to_day);
    if (problem == BOOKS_BANKBOOK_REJECT_CLOSED) return month != 0 ? month : given->from_day;
    if (problem != BOOKS_BANKBOOK_REJECT_NOT_ACTIVE) return 0;
    if (!bankbook_active(book, &first)) return given->from_day;
    return bankbook_active(book, &last) ? given->from_day : given->to_day;
}

static void bankbook_statement_refused(const bankbook_reply *reply, const books_submit_statement *request,
                                       const books_bankbook_statement_set *given, uint8_t problem) {
    books_bankbook_rejected rejected = {.subject = given->statement, .day = given->from_day,
                                        .request = BOOKS_REQUEST_SUBMIT_STATEMENT, .reason = problem};
    books_answered answered = bankbook_answered_of(reply->call, BOOKS_OUTCOME_REFUSED, problem);
    answered.account = request->account;
    answered.subject = given->statement;
    answered.added = (uint8_t)(request->statement == 0u ? 1u : 0u);
    answered.from_day = bankbook_day_or_zero(bankbook_refusal_day(reply->book, given, problem));
    if (bankbook_refuse(reply, &rejected)) (void)bankbook_answer_lines(reply, &answered);
}

static void bankbook_statement_answered(const bankbook_reply *reply, const books_submit_statement *request,
                                    books_bankbook_statement_set *given, uint8_t problem) {
    uint8_t outcome = problem == BANKBOOK_NOTHING ? BOOKS_OUTCOME_UNCHANGED : BOOKS_OUTCOME_DONE;
    books_answered answered = bankbook_answered_of(reply->call, outcome, 0);
    if (given->statement == 0u && outcome == BOOKS_OUTCOME_DONE) {
        given->statement = (uint16_t)(bankbook_statements_used(reply->book) + 1u);
    }
    answered.account = given->account;
    answered.subject = given->statement != 0u ? given->statement : bankbook_equal_held(reply->book, given);
    answered.added = (uint8_t)(request->statement == 0u ? 1u : 0u);
    if (outcome == BOOKS_OUTCOME_DONE && !bankbook_emit_statement_set(reply->out, given)) return;
    (void)bankbook_answer_lines(reply, &answered);
}

static books_bankbook_statement_set bankbook_command_of(const bankbook_book *book,
                                                        const books_submit_statement *request) {
    const books_bankbook_statement_set *held = bankbook_statement(book, request->statement);
    books_bankbook_statement_set given = bankbook_given_statement(request);
    if (held != NULL) {
        given = *held;
        given.file = request->file;
        given.void_reason = 0;
    }
    return given;
}

void bankbook_on_submit_statement(const ev_view *view, const ev_head *head, const books_submit_statement *event,
                                  ev_out *out) {
    bankbook_reply reply = {.book = bankbook_read_book(view), .call = &event->call, .out = out};
    books_bankbook_statement_set given;
    uint8_t problem;
    (void)head;
    if (!bankbook_call_holds(&event->call) || event->account > BOOKS_ACCOUNTS_MAX) return;
    if (event->statement > BOOKS_STATEMENTS_MAX) return;
    if (reply.book == NULL) {
        bankbook_answer_broken(&reply);
        return;
    }
    given = bankbook_command_of(reply.book, event);
    problem = bankbook_statement_standing(reply.book, &given);
    if (problem == BANKBOOK_VALID || problem == BANKBOOK_NOTHING) {
        bankbook_statement_answered(&reply, event, &given, problem);
        return;
    }
    bankbook_statement_refused(&reply, event, &given, problem);
}
