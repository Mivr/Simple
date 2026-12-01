#include <string.h>

#include "systems/club/books/bankbook/src/bankbook_internal.h"

static bool same_but_file(const bankbook_statement_t *held, const bankbook_statement_t *update) {
    return held->account == update->account && held->source == update->source &&
           held->from_day == update->from_day && held->to_day == update->to_day &&
           held->opening_cents == update->opening_cents && held->closing_cents == update->closing_cents &&
           held->n_lines == update->n_lines && held->source_file == update->source_file &&
           memcmp(held->checksum, update->checksum, sizeof held->checksum) == 0;
}

static uint8_t update_problem(const bankbook_statement_t *held, const bankbook_statement_t *update) {
    if (!same_but_file(held, update)) return BANKBOOK_REJECT_CHANGED;
    return held->file == update->file ? BANKBOOK_NOTHING : BANKBOOK_VALID;
}

static bool same_statement(const bankbook_statement_t *held, const bankbook_statement_t *given) {
    return held->account == given->account && held->from_day == given->from_day && held->to_day == given->to_day &&
           held->opening_cents == given->opening_cents && held->closing_cents == given->closing_cents &&
           held->n_lines == given->n_lines && memcmp(held->checksum, given->checksum, sizeof held->checksum) == 0;
}

static bool held_already(const bankbook_slice_t *slice, const bankbook_statement_t *given) {
    uint32_t used = bankbook_statements_used(slice), position;
    for (position = 0; position < used; position++) {
        if (same_statement(&slice->statements[position], given)) return true;
    }
    return false;
}

static uint8_t days_problem(const bankbook_account_t *account, const bankbook_statement_t *given) {
    if (!bankbook_day_ok(given->from_day) || !bankbook_day_ok(given->to_day)) return BANKBOOK_REJECT_BAD_DATE;
    if (given->to_day < given->from_day || given->to_day - given->from_day >= BANKBOOK_RANGE_DAYS_MAX) {
        return BANKBOOK_REJECT_BAD_DATE;
    }
    if (!bankbook_active_on(account, given->from_day) || !bankbook_active_on(account, given->to_day)) {
        return BANKBOOK_REJECT_NOT_ACTIVE;
    }
    if (!bankbook_within(given->opening_cents, BANKBOOK_BALANCE_MAX_CENTS) ||
        !bankbook_within(given->closing_cents, BANKBOOK_BALANCE_MAX_CENTS)) {
        return BANKBOOK_REJECT_BAD_AMOUNT;
    }
    return BANKBOOK_VALID;
}

static uint8_t addition_problem(const bankbook_slice_t *slice, const monthend_slice_t *monthend,
                                const bankbook_account_t *account, const bankbook_statement_t *given) {
    uint8_t problem = days_problem(account, given);
    if (problem != BANKBOOK_VALID) return problem;
    if (held_already(slice, given)) return BANKBOOK_NOTHING;
    if (bankbook_months_closed(monthend, given->from_day, given->to_day)) return BANKBOOK_REJECT_CLOSED;
    if (bankbook_statements_used(slice) >= BANKBOOK_STATEMENTS_CAP) return BANKBOOK_REJECT_FULL;
    return BANKBOOK_VALID;
}

static uint8_t statement_standing(const bankbook_slice_t *slice, const monthend_slice_t *monthend,
                                  const bankbook_statement_t *given) {
    const bankbook_account_t *account;
    const bankbook_statement_t *held;
    uint8_t problem = bankbook_statement_problem(given);
    if (problem != BANKBOOK_VALID) return problem;
    account = bankbook_account(slice, given->account);
    held = bankbook_statement(slice, given->statement);
    if (account == NULL || (given->statement != 0 && held == NULL)) return BANKBOOK_REJECT_UNKNOWN;
    if (held != NULL) return update_problem(held, given);
    return addition_problem(slice, monthend, account, given);
}

void bankbook_react_statement(const bankbook_slice_t *slice, const monthend_slice_t *monthend, const ev_t *command,
                              rx_emit_t *out) {
    bankbook_statement_t given;
    uint8_t problem;
    if (!ev_get(command, bankbook_row(BANKBOOK_PUT_STATEMENT), &given, sizeof given)) return;
    problem = statement_standing(slice, monthend, &given);
    if (problem == BANKBOOK_NOTHING) return;
    if (problem != BANKBOOK_VALID) {
        bankbook_refuse_id(out, command, given.statement, given.from_day, problem);
        return;
    }
    if (given.statement == 0) given.statement = (uint16_t)(bankbook_statements_used(slice) + 1u);
    bankbook_emit(out, command, BANKBOOK_STATEMENT_SET, &given, sizeof given);
}

static uint8_t held_void_reason(const bankbook_slice_t *slice, const bankbook_void_t *decision, bool *known) {
    const bankbook_line_t *line = NULL;
    const bankbook_statement_t *statement = NULL;
    if (decision->what == BANKBOOK_VOID_LINE) line = bankbook_line(slice, decision->id);
    if (decision->what == BANKBOOK_VOID_STATEMENT && decision->id <= UINT16_MAX) {
        statement = bankbook_statement(slice, (uint16_t)decision->id);
    }
    *known = line != NULL || statement != NULL;
    if (line != NULL) return line->void_reason;
    return statement != NULL ? statement->void_reason : 0;
}

static bool void_in_closed_month(const bankbook_slice_t *slice, const monthend_slice_t *monthend,
                                 const bankbook_void_t *decision) {
    const bankbook_statement_t *statement;
    if (decision->what == BANKBOOK_VOID_LINE) {
        int32_t booked_day = bankbook_line(slice, decision->id)->booked_day;
        return bankbook_months_closed(monthend, booked_day, booked_day);
    }
    statement = bankbook_statement(slice, (uint16_t)decision->id);
    return bankbook_months_closed(monthend, statement->from_day, statement->to_day);
}

static uint8_t void_standing(const bankbook_slice_t *slice, const monthend_slice_t *monthend,
                             const bankbook_void_t *decision) {
    bool known = false;
    uint8_t problem = bankbook_void_problem(decision);
    uint8_t reason;
    if (problem != BANKBOOK_VALID) return problem;
    reason = held_void_reason(slice, decision, &known);
    if (!known) return BANKBOOK_REJECT_UNKNOWN;
    if (reason != 0) return BANKBOOK_REJECT_VOIDED;
    if (void_in_closed_month(slice, monthend, decision)) return BANKBOOK_REJECT_CLOSED;
    return BANKBOOK_VALID;
}

void bankbook_react_void(const bankbook_slice_t *slice, const monthend_slice_t *monthend, const ev_t *command,
                         rx_emit_t *out) {
    bankbook_void_t decision;
    uint8_t problem;
    if (!ev_get(command, bankbook_row(BANKBOOK_VOID), &decision, sizeof decision)) return;
    problem = void_standing(slice, monthend, &decision);
    if (problem != BANKBOOK_VALID) {
        bankbook_refuse_id(out, command, decision.id, 0, problem);
        return;
    }
    bankbook_emit(out, command, BANKBOOK_VOIDED, &decision, sizeof decision);
}
