#include "systems/money/bank/wallet/src/wallet_glue.h"

static bool name_same(const wallet_payee *payee, const bank_wallet_name *name) {
    core_str_t stored = wallet_payee_text(payee, name->field);
    core_str_t given = {name->text, name->len};
    uint8_t cut_flag = name->field == BANK_NAME_FRIENDLY ? BANK_BENEFICIARY_FRIENDLY_CUT : BANK_BENEFICIARY_NAME_CUT;
    bool stored_cut = (payee->flags & cut_flag) != 0;
    bool given_cut = (name->flags & BANK_NAME_CUT) != 0;
    return stored_cut == given_cut && wallet_text_order(stored, given) == 0;
}

void wallet_on_put_beneficiary_name(const ev_view *view, const ev_head *head, const bank_wallet_name *event, ev_out *out) {
    const wallet_book *book = wallet_read_book(view);
    uint32_t place = 0;
    uint8_t reason;
    (void)head;
    if (book == NULL) return;
    reason = wallet_name_problem(event);
    if (reason == WALLET_NO_PROBLEM && !wallet_find_payee(book, event->account, &place)) {
        reason = BANK_WALLET_REJECT_UNKNOWN;
    }
    if (reason != WALLET_NO_PROBLEM) {
        (void)wallet_reject(out, event->account, BANK_WALLET_COMMAND_PUT_BENEFICIARY_NAME, reason);
        return;
    }
    if (name_same(&book->payees[place], event)) return;
    (void)wallet_emit_beneficiary_named(out, event);
}
