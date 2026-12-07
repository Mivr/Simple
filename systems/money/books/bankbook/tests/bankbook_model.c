#include "systems/money/books/bankbook/tests/bankbook_model.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { KIND_LAST = 4, CURRENCY_LAST = 999, IBAN_KINDS_VALID = 2, RANGE_DAYS = 400 };

void bankbook_model_reset(model_book *book) {
    memset(book, 0, sizeof *book);
}

bool model_day_ok(int32_t day) {
    return day >= BOOKS_DAY_MIN && day <= BOOKS_DAY_MAX;
}

bool bankbook_model_active(const model_account *account, int32_t day) {
    if (day < account->opened_day) return false;
    return account->closed_day == 0 || day <= account->closed_day;
}

bool model_month_closed(const model_book *book, int32_t day) {
    int32_t month = eutime_month_first(day);
    if (month == 0) return false;
    for (uint32_t index = 0; index < book->n_closed; index++) {
        if (book->closed[index] == month) return true;
    }
    return false;
}

int32_t model_closed_in(const model_book *book, int32_t from_day, int32_t to_day) {
    for (int32_t month = eutime_month_first(from_day); month != 0 && month <= to_day;
         month = eutime_month_next(month)) {
        if (model_month_closed(book, month)) return month;
    }
    return 0;
}

static bool account_fields_ok(const model_account *command) {
    if (command->kind < 1u || command->kind > KIND_LAST) return false;
    if (command->currency < 1u || command->currency > CURRENCY_LAST) return false;
    return command->label < MODEL_LABELS_VALID && command->iban < IBAN_KINDS_VALID;
}

static uint8_t account_check(const model_account *command) {
    if (!account_fields_ok(command)) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    if (!model_day_ok(command->opened_day)) return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    if (command->closed_day == 0) return BANKBOOK_VALID;
    if (!model_day_ok(command->closed_day) || command->closed_day < command->opened_day) {
        return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    }
    return BANKBOOK_VALID;
}

static uint32_t label_owner(const model_book *book, uint8_t label) {
    for (uint32_t index = 0; index < book->n_accounts; index++) {
        if (book->accounts[index].label == label) return index + 1u;
    }
    return 0;
}

static bool days_kept(const model_book *book, uint32_t account, const model_account *command) {
    for (uint32_t index = 0; index < book->n_statements; index++) {
        const model_statement *statement = &book->statements[index];
        if (statement->account != account) continue;
        if (!bankbook_model_active(command, statement->from_day) || !bankbook_model_active(command, statement->to_day)) return false;
    }
    for (uint32_t index = 0; index < book->n_lines; index++) {
        const model_line *line = &book->lines[index];
        if (line->account == account && !bankbook_model_active(command, line->booked_day)) return false;
    }
    return true;
}

static model_account changed_account(const model_account *held, const books_set_account *request,
                                     const model_account_side *side) {
    model_account command = *held;
    if (request->kind != 0u) command.kind = request->kind;
    if (request->currency != 0u) command.currency = request->currency;
    if (side->iban != 0u) command.iban = side->iban;
    if ((request->given & BOOKS_ACCOUNT_GIVEN_LABEL) != 0u) command.label = side->label;
    if ((request->given & BOOKS_ACCOUNT_GIVEN_OPENED) != 0u) command.opened_day = request->opened_day;
    if ((request->given & BOOKS_ACCOUNT_GIVEN_CLOSED) != 0u) command.closed_day = request->closed_day;
    return command;
}

static bool same_account(const model_account *left, const model_account *right) {
    return left->kind == right->kind && left->currency == right->currency && left->opened_day == right->opened_day &&
           left->closed_day == right->closed_day && left->label == right->label && left->iban == right->iban;
}

static model_answer answer_of(model_book *book, uint8_t problem) {
    model_answer answer = {.outcome = BOOKS_OUTCOME_DONE, .reason = 0};
    if (problem == BENCH_NOTHING) answer.outcome = BOOKS_OUTCOME_UNCHANGED;
    if (problem == BANKBOOK_VALID || problem == BENCH_NOTHING) return answer;
    answer.outcome = BOOKS_OUTCOME_REFUSED;
    answer.reason = problem;
    book->n_rejected++;
    return answer;
}

static uint8_t change_problem(const model_book *book, uint32_t account, const model_account *command) {
    const model_account *held = &book->accounts[account - 1u];
    uint32_t owner = label_owner(book, command->label);
    uint8_t problem = account_check(command);
    if (problem != BANKBOOK_VALID) return problem;
    if (held->kind != command->kind || held->currency != command->currency || held->iban != command->iban) {
        return BOOKS_BANKBOOK_REJECT_FIXED;
    }
    if (!days_kept(book, account, command)) return BOOKS_BANKBOOK_REJECT_HAS_LINES;
    if (same_account(held, command)) return BENCH_NOTHING;
    return owner != 0u && owner != account ? BOOKS_BANKBOOK_REJECT_BAD_FIELD : BANKBOOK_VALID;
}

static uint8_t add_problem(const model_book *book, const model_account *command) {
    uint8_t problem = account_check(command);
    if (problem != BANKBOOK_VALID) return problem;
    if (book->n_accounts >= BOOKS_ACCOUNTS_MAX) return BOOKS_BANKBOOK_REJECT_FULL;
    return label_owner(book, command->label) != 0u ? BOOKS_BANKBOOK_REJECT_BAD_FIELD : BANKBOOK_VALID;
}

model_answer bankbook_model_put_account(model_book *book, const books_set_account *request, const model_account_side *side) {
    model_account command = {.kind = request->kind, .currency = request->currency, .opened_day = request->opened_day,
                             .closed_day = request->closed_day, .label = side->label, .iban = side->iban};
    uint8_t problem;
    if (request->account > book->n_accounts) return answer_of(book, BOOKS_BANKBOOK_REJECT_UNKNOWN);
    if (request->account != 0u) command = changed_account(&book->accounts[request->account - 1u], request, side);
    problem = request->account == 0u ? add_problem(book, &command) : change_problem(book, request->account, &command);
    if (problem == BANKBOOK_VALID && request->account == 0u) book->accounts[book->n_accounts++] = command;
    if (problem == BANKBOOK_VALID && request->account != 0u) book->accounts[request->account - 1u] = command;
    return answer_of(book, problem);
}

static bool same_statement(const model_statement *held, const books_submit_statement *request) {
    return held->account == request->account && held->from_day == request->from_day &&
           held->to_day == request->to_day && held->opening_cents == request->opening_cents &&
           held->closing_cents == request->closing_cents && held->n_lines == request->n_lines;
}

static bool within(int64_t value, int64_t limit) {
    return value <= limit && value >= -limit;
}

static bool range_ok(const books_submit_statement *request) {
    if (!model_day_ok(request->from_day) || !model_day_ok(request->to_day)) return false;
    return request->to_day >= request->from_day && (int64_t)request->to_day - request->from_day < RANGE_DAYS;
}

static uint8_t days_and_amounts(const model_book *book, const books_submit_statement *request) {
    const model_account *account = &book->accounts[request->account - 1u];
    if (!range_ok(request)) return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    if (!bankbook_model_active(account, request->from_day) || !bankbook_model_active(account, request->to_day)) {
        return BOOKS_BANKBOOK_REJECT_NOT_ACTIVE;
    }
    if (!within(request->opening_cents, BANKBOOK_BALANCE_MAX_CENTS) ||
        !within(request->closing_cents, BANKBOOK_BALANCE_MAX_CENTS)) {
        return BOOKS_BANKBOOK_REJECT_BAD_AMOUNT;
    }
    return BANKBOOK_VALID;
}

static uint8_t new_statement_problem(const model_book *book, const books_submit_statement *request) {
    uint8_t problem = days_and_amounts(book, request);
    if (problem != BANKBOOK_VALID) return problem;
    for (uint32_t index = 0; index < book->n_statements; index++) {
        if (same_statement(&book->statements[index], request)) return BENCH_NOTHING;
    }
    if (model_closed_in(book, request->from_day, request->to_day) != 0) return BOOKS_BANKBOOK_REJECT_CLOSED;
    return book->n_statements >= MODEL_STATEMENTS ? BOOKS_BANKBOOK_REJECT_FULL : BANKBOOK_VALID;
}

static uint8_t statement_problem(const model_book *book, const books_submit_statement *request) {
    const model_statement *held = NULL;
    if (request->statement != 0u && request->statement <= book->n_statements) {
        held = &book->statements[request->statement - 1u];
        return held->file == request->file ? BENCH_NOTHING : BANKBOOK_VALID;
    }
    if (request->account == 0u || request->source < BOOKS_STATEMENT_FILE || request->source > BOOKS_STATEMENT_API) {
        return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    }
    if (request->account > book->n_accounts || request->statement != 0u) return BOOKS_BANKBOOK_REJECT_UNKNOWN;
    return new_statement_problem(book, request);
}

model_answer model_put_statement(model_book *book, const books_submit_statement *request) {
    uint8_t problem = statement_problem(book, request);
    model_statement made = {.account = request->account, .source = request->source, .from_day = request->from_day,
                            .to_day = request->to_day, .opening_cents = request->opening_cents,
                            .closing_cents = request->closing_cents, .n_lines = request->n_lines,
                            .file = request->file};
    if (problem == BANKBOOK_VALID && request->statement != 0u) {
        book->statements[request->statement - 1u].file = request->file;
    } else if (problem == BANKBOOK_VALID) {
        book->statements[book->n_statements++] = made;
    }
    return answer_of(book, problem);
}

void bankbook_model_close(model_book *book, int32_t month) {
    if (month == 0 || eutime_month_first(month) != month || model_month_closed(book, month)) return;
    if (book->n_closed < MODEL_MONTHS) book->closed[book->n_closed++] = month;
}

void bankbook_model_reopen(model_book *book, int32_t month) {
    for (uint32_t index = 0; index < book->n_closed; index++) {
        if (book->closed[index] != month) continue;
        book->closed[index] = book->closed[book->n_closed - 1u];
        book->n_closed--;
        return;
    }
}
