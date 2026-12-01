#include <string.h>

#include "systems/club/books/bankbook/src/bankbook_internal.h"

static bool fixed_fields_differ(const bankbook_account_t *held, const bankbook_account_t *update) {
    if (held->kind != update->kind || held->currency != update->currency) return true;
    return held->iban_len != update->iban_len || memcmp(held->iban, update->iban, sizeof held->iban) != 0;
}

static bool statements_inside(const bankbook_slice_t *slice, const bankbook_account_t *update) {
    uint32_t used = bankbook_statements_used(slice), position;
    for (position = 0; position < used; position++) {
        const bankbook_statement_t *statement = &slice->statements[position];
        if (statement->account != update->account) continue;
        if (!bankbook_active_on(update, statement->from_day) || !bankbook_active_on(update, statement->to_day)) {
            return false;
        }
    }
    return true;
}

static bool lines_inside(const bankbook_slice_t *slice, const bankbook_account_t *update) {
    uint32_t used = bankbook_lines_used(slice), position;
    for (position = 0; position < used; position++) {
        const bankbook_line_t *line = &slice->lines[position].line;
        if (line->account == update->account && !bankbook_active_on(update, line->booked_day)) return false;
    }
    return true;
}

static uint8_t label_owner(const bankbook_slice_t *slice, const bankbook_account_t *account) {
    core_str_t label = {account->label, account->label_len};
    return bankbook_account_by_label(slice, label);
}

static uint8_t update_problem(const bankbook_slice_t *slice, const bankbook_account_t *update) {
    const bankbook_account_t *held = bankbook_account(slice, update->account);
    uint8_t owner = label_owner(slice, update);
    if (held == NULL) return BANKBOOK_REJECT_UNKNOWN;
    if (fixed_fields_differ(held, update)) return BANKBOOK_REJECT_FIXED;
    if (!statements_inside(slice, update) || !lines_inside(slice, update)) return BANKBOOK_REJECT_HAS_LINES;
    if (memcmp(held, update, sizeof *held) == 0) return BANKBOOK_NOTHING;
    if (owner != 0 && owner != update->account) return BANKBOOK_REJECT_BAD_FIELD;
    return BANKBOOK_VALID;
}

static uint8_t addition_problem(const bankbook_slice_t *slice, const bankbook_account_t *account) {
    if (bankbook_accounts_used(slice) >= BANKBOOK_ACCOUNTS_CAP) return BANKBOOK_REJECT_FULL;
    if (label_owner(slice, account) != 0) return BANKBOOK_REJECT_BAD_FIELD;
    return BANKBOOK_VALID;
}

void bankbook_react_account(const bankbook_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    bankbook_account_t account;
    uint8_t problem;
    if (!ev_get(command, bankbook_row(BANKBOOK_PUT_ACCOUNT), &account, sizeof account)) return;
    problem = bankbook_account_problem(&account);
    if (problem == BANKBOOK_VALID) {
        problem = account.account != 0 ? update_problem(slice, &account) : addition_problem(slice, &account);
    }
    if (problem == BANKBOOK_NOTHING) return;
    if (problem != BANKBOOK_VALID) {
        bankbook_refuse_id(out, command, account.account, 0, problem);
        return;
    }
    if (account.account == 0) account.account = (uint8_t)(bankbook_accounts_used(slice) + 1u);
    bankbook_emit(out, command, BANKBOOK_ACCOUNT_SET, &account, sizeof account);
}

void bankbook_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    const bankbook_slice_t *slice;
    const monthend_slice_t *monthend;
    if (slices == NULL || slices[0] == NULL || slices[1] == NULL || event == NULL || out == NULL) return;
    slice = slices[0];
    monthend = slices[1];
    switch (event->h.type) {
    case BANKBOOK_PUT_ACCOUNT: bankbook_react_account(slice, event, out); break;
    case BANKBOOK_PUT_STATEMENT: bankbook_react_statement(slice, monthend, event, out); break;
    case BANKBOOK_PUT_LINE: bankbook_react_line(slice, monthend, event, out); break;
    case BANKBOOK_PUT_TEXT: bankbook_react_text(slice, event, out); break;
    case BANKBOOK_VOID: bankbook_react_void(slice, monthend, event, out); break;
    default: break;
    }
}
