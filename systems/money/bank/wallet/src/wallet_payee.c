#include <string.h>

#include "systems/money/bank/wallet/src/wallet_glue.h"

static bool emit_gone(ev_out *out, const wallet_payee *payee) {
    bank_wallet_beneficiary gone;
    memset(&gone, 0, sizeof gone);
    memcpy(gone.account, payee->account, BANK_ID_BYTES);
    memcpy(gone.iban, payee->iban, sizeof gone.iban);
    gone.iban_len = payee->iban_len;
    gone.flags = (uint8_t)((payee->flags & BANK_BENEFICIARY_ARCHIVED) | BANK_BENEFICIARY_GONE);
    gone.currency = payee->currency;
    return wallet_emit_beneficiary_set(out, &gone);
}

bool wallet_mark_gone(ev_out *out, const wallet_book *book, const uint8_t *above, const uint8_t *below) {
    uint32_t used = wallet_payees_used(book);
    uint32_t marked = 0;
    for (uint32_t index = 0; index < used && marked < WALLET_GONE_PER_PUT; index++) {
        const wallet_payee *payee = &book->payees[index];
        if (below != NULL && wallet_account_order(payee->account, below) >= 0) return true;
        if ((payee->flags & BANK_BENEFICIARY_GONE) != 0 || wallet_account_order(payee->account, above) <= 0) continue;
        if (!emit_gone(out, payee)) return false;
        marked++;
    }
    return true;
}

static bool payee_same(const wallet_payee *payee, const bank_wallet_beneficiary *beneficiary) {
    if ((payee->flags & BANK_BENEFICIARY_GONE) != 0) return false;
    if ((payee->flags & BANK_BENEFICIARY_ARCHIVED) != (beneficiary->flags & BANK_BENEFICIARY_ARCHIVED)) return false;
    return payee->currency == beneficiary->currency && payee->iban_len == beneficiary->iban_len &&
           memcmp(payee->iban, beneficiary->iban, sizeof payee->iban) == 0;
}

static void put_one(ev_out *out, const wallet_book *book, const bank_wallet_beneficiary *beneficiary) {
    bank_wallet_beneficiary fact = *beneficiary;
    uint32_t place = 0;
    if (wallet_find_payee(book, beneficiary->account, &place)) {
        if (payee_same(&book->payees[place], beneficiary)) return;
    } else if (wallet_payees_used(book) >= WALLET_PAYEES_CAP) {
        (void)wallet_reject(out, beneficiary->account, BANK_WALLET_COMMAND_PUT_BENEFICIARY, BANK_WALLET_REJECT_FULL);
        return;
    }
    memset(fact.prev_account, 0, sizeof fact.prev_account);
    (void)wallet_emit_beneficiary_set(out, &fact);
}

static uint8_t put_problem(const bank_wallet_beneficiary *beneficiary, bool end) {
    if (!end) return wallet_beneficiary_problem(beneficiary, WALLET_PUT_FLAGS);
    return wallet_bytes_zero(beneficiary->reserved, sizeof beneficiary->reserved) ? WALLET_NO_PROBLEM
                                                                                : BANK_WALLET_REJECT_BAD_FIELD;
}

void wallet_on_put_beneficiary(const ev_view *view, const ev_head *head, const bank_wallet_beneficiary *event, ev_out *out) {
    const wallet_book *book = wallet_read_book(view);
    bool end = wallet_account_zero(event->account);
    uint8_t reason = put_problem(event, end);
    (void)head;
    if (book == NULL) return;
    if (reason != WALLET_NO_PROBLEM) {
        (void)wallet_reject(out, event->account, BANK_WALLET_COMMAND_PUT_BENEFICIARY, reason);
        return;
    }
    if (!wallet_mark_gone(out, book, event->prev_account, end ? NULL : event->account)) return;
    if (!end) put_one(out, book, event);
}
