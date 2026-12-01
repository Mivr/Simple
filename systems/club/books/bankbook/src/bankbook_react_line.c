#include <string.h>

#include "systems/club/books/bankbook/src/bankbook_internal.h"

static uint8_t statement_problem(const bankbook_slice_t *slice, const bankbook_line_t *line) {
    const bankbook_statement_t *statement = bankbook_statement(slice, line->statement);
    if (statement == NULL || statement->account != line->account) return BANKBOOK_REJECT_UNKNOWN;
    if (statement->void_reason != 0) return BANKBOOK_REJECT_VOIDED;
    if (line->booked_day < statement->from_day || line->booked_day > statement->to_day) {
        return BANKBOOK_REJECT_BAD_DATE;
    }
    return BANKBOOK_VALID;
}

static bool value_day_ok(const bankbook_line_t *line) {
    if (line->value_day == 0) return true;
    if (!bankbook_day_ok(line->value_day)) return false;
    return line->value_day - line->booked_day <= BANKBOOK_VALUE_DAYS_MAX &&
           line->booked_day - line->value_day <= BANKBOOK_VALUE_DAYS_MAX;
}

static bool amounts_ok(const bankbook_line_t *line) {
    if (line->amount_cents == 0 || !bankbook_within(line->amount_cents, BANKBOOK_AMOUNT_MAX_CENTS)) return false;
    return line->balance_cents == BANKBOOK_NO_BALANCE ||
           bankbook_within(line->balance_cents, BANKBOOK_BALANCE_MAX_CENTS);
}

static bool active_for(const bankbook_slice_t *slice, const bankbook_line_t *line) {
    const bankbook_account_t *account = bankbook_account(slice, line->account);
    return account != NULL && bankbook_active_on(account, line->booked_day);
}

static bool same_content(const bankbook_line_t *held, const bankbook_line_t *given) {
    return held->kind == given->kind && held->booked_day == given->booked_day &&
           held->value_day == given->value_day && held->amount_cents == given->amount_cents &&
           held->balance_cents == given->balance_cents && held->rows == given->rows && held->flags == given->flags &&
           held->name_len == given->name_len && held->reference_len == given->reference_len &&
           held->party_account_len == given->party_account_len && held->subtype == given->subtype;
}

static uint8_t known_ref_problem(const bankbook_slice_t *slice, const bankbook_line_t *line) {
    bool aggregate = (line->flags & BANKBOOK_LINE_AGGREGATE) != 0;
    uint32_t held = bankbook_line_by_ref(slice, line->account, line->bank_ref, aggregate);
    if (held == 0) return BANKBOOK_VALID;
    return same_content(bankbook_line(slice, held), line) ? BANKBOOK_NOTHING : BANKBOOK_REJECT_CHANGED;
}

static uint8_t room_problem(const bankbook_slice_t *slice, const bankbook_line_t *line) {
    uint32_t texts = (uint32_t)line->name_len + line->reference_len + line->party_account_len;
    if (bankbook_lines_used(slice) >= BANKBOOK_LINES_CAP) return BANKBOOK_REJECT_FULL;
    if (BANKBOOK_POOL_BYTES - bankbook_pool_used(slice) < texts) return BANKBOOK_REJECT_TEXTS_FULL;
    return BANKBOOK_VALID;
}

static uint8_t line_standing(const bankbook_slice_t *slice, const monthend_slice_t *monthend,
                             const bankbook_line_t *line) {
    uint8_t problem = bankbook_line_problem(line);
    if (problem == BANKBOOK_VALID) problem = statement_problem(slice, line);
    if (problem != BANKBOOK_VALID) return problem;
    if (!value_day_ok(line)) return BANKBOOK_REJECT_BAD_DATE;
    if (!amounts_ok(line)) return BANKBOOK_REJECT_BAD_AMOUNT;
    if (!active_for(slice, line)) return BANKBOOK_REJECT_NOT_ACTIVE;
    problem = known_ref_problem(slice, line);
    if (problem != BANKBOOK_VALID) return problem;
    if (bankbook_months_closed(monthend, line->booked_day, line->booked_day)) return BANKBOOK_REJECT_CLOSED;
    return room_problem(slice, line);
}

void bankbook_react_line(const bankbook_slice_t *slice, const monthend_slice_t *monthend, const ev_t *command,
                         rx_emit_t *out) {
    bankbook_line_t line;
    uint8_t problem;
    if (!ev_get(command, bankbook_row(BANKBOOK_PUT_LINE), &line, sizeof line)) return;
    problem = line_standing(slice, monthend, &line);
    if (problem == BANKBOOK_NOTHING) return;
    if (problem != BANKBOOK_VALID) {
        bankbook_refuse_id(out, command, line.line, line.booked_day, problem);
        return;
    }
    line.line = bankbook_lines_used(slice) + 1u;
    bankbook_emit(out, command, BANKBOOK_LINE_SET, &line, sizeof line);
}
