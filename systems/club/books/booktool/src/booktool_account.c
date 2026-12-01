#include <string.h>

#include "systems/club/books/booktool/src/booktool_account.h"

static bool add_ready(const booktool_account_args_t *given, core_buf_t *text) {
    if (!given->has_label) return booktool_required("label", text);
    if (!given->has_kind) return booktool_required("kind", text);
    if (!given->has_currency) return booktool_required("currency", text);
    if (!given->has_opened) return booktool_required("opened_date", text);
    return true;
}

static bool iban_differs(const booktool_account_args_t *given, const bankbook_account_t *held) {
    if (given->record.iban_len != held->iban_len) return true;
    return memcmp(given->record.iban, held->iban, held->iban_len) != 0;
}

static bool fixed_differs(const booktool_account_args_t *given, const bankbook_account_t *held) {
    if (given->has_kind && given->record.kind != held->kind) return true;
    if (given->has_currency && given->record.currency != held->currency) return true;
    return given->has_iban && iban_differs(given, held);
}

static bool change_ready(const booktool_run_t *run, const booktool_account_args_t *given, core_buf_t *text) {
    const bankbook_account_t *held = bankbook_account(run->book, given->account);
    if (!given->has_label && !given->has_opened && !given->has_closed) {
        return booktool_fail(text, "account: give label, opened_date or closed_date to change.");
    }
    if (held == NULL || fixed_differs(given, held)) {
        return booktool_refuse_with(text, "kind, currency and IBAN cannot change; add a new account instead");
    }
    return true;
}

static bankbook_account_t changed(const booktool_run_t *run, const booktool_account_args_t *given) {
    bankbook_account_t command = *bankbook_account(run->book, given->account);
    if (given->has_label) {
        memset(command.label, 0, sizeof command.label);
        memcpy(command.label, given->record.label, given->record.label_len);
        command.label_len = given->record.label_len;
    }
    if (given->has_opened) command.opened_day = given->record.opened_day;
    if (given->has_closed) command.closed_day = given->record.closed_day;
    return command;
}

static bool label_free(const booktool_run_t *run, const bankbook_account_t *command, core_buf_t *text) {
    core_str_t label = {command->label, command->label_len};
    uint8_t other = bankbook_account_by_label(run->book, label);
    if (other == 0 || other == command->account) return true;
    booktool_put(text, "Refused: ");
    core_buf_put_str(text, label);
    booktool_put(text, " is already used by account ");
    core_buf_put_u64(text, other);
    return booktool_fail(text, "; nothing changed.");
}

static bool refused(const booktool_run_t *run, const bankbook_account_t *command, uint8_t reason, core_buf_t *text) {
    booktool_refusal_t refusal = {BOOKTOOL_OBJECT_ACCOUNT, reason, command->account, command->account, 0};
    if (reason == BANKBOOK_REJECT_BAD_DATE) return booktool_refuse_with(text, "closed_date is before opened_date");
    if (reason == BANKBOOK_REJECT_HAS_LINES) refusal.day = booktool_first_outside(run->book, command);
    if (reason != BANKBOOK_REJECT_UNKNOWN) return booktool_refuse(text, run, &refusal);
    booktool_put(text, "Refused: account ");
    core_buf_put_u64(text, command->account);
    return booktool_fail(text, " is not known; nothing changed.");
}

static bool answered(const booktool_run_t *run, const booktool_result_t *result, bool adding, core_buf_t *text) {
    bankbook_account_t fact;
    if (!booktool_fact(run->ctx, result, BANKBOOK_ACCOUNT_SET, &fact, sizeof fact)) {
        return booktool_not_recorded(text, adding ? "added" : "changed");
    }
    booktool_put(text, adding ? "Added account " : "Changed account ");
    core_buf_put_u64(text, fact.account);
    if (adding) {
        core_buf_put_char(text, ' ');
        core_buf_put(text, fact.label, fact.label_len);
    }
    booktool_put_line(text, ".");
    booktool_put_account_line(text, run, fact.account);
    return true;
}

static bool answer(const booktool_run_t *run, const bankbook_account_t *command, core_buf_t *text) {
    bool adding = command->account == 0;
    booktool_result_t result =
        booktool_submit(run->ctx, BANKBOOK_PUT_ACCOUNT, command, sizeof *command, BANKBOOK_ACCOUNT_SET);
    switch (result.outcome) {
    case BOOKTOOL_ANSWERED: return answered(run, &result, adding, text);
    case BOOKTOOL_REFUSED: return refused(run, command, result.reason, text);
    case BOOKTOOL_NO_FACT:
        booktool_put_line(text, "Unchanged.");
        booktool_put_account_line(text, run, command->account);
        return true;
    default: return booktool_not_recorded(text, adding ? "added" : "changed");
    }
}

bool booktool_set_account(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    booktool_account_args_t given;
    bankbook_account_t command;
    if (!booktool_account_args(run, args, &given, text)) return false;
    if (given.account == 0 && !add_ready(&given, text)) return false;
    if (given.account != 0 && !change_ready(run, &given, text)) return false;
    command = given.account == 0 ? given.record : changed(run, &given);
    if (!label_free(run, &command, text)) return false;
    return answer(run, &command, text);
}
