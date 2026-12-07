#include <string.h>

#include "systems/money/bank/wallet/tests/wallet_model.h"

static void add_gone(model_result *result, const wallet_payee *payee) {
    bank_wallet_beneficiary gone;
    memset(&gone, 0, sizeof gone);
    memcpy(gone.account, payee->account, BANK_ID_BYTES);
    memcpy(gone.iban, payee->iban, BANK_IBAN_MAX);
    gone.iban_len = payee->iban_len;
    gone.flags = (uint8_t)((payee->flags & BANK_BENEFICIARY_ARCHIVED) | BANK_BENEFICIARY_GONE);
    gone.currency = payee->currency;
    model_add_fact(result, BANK_WALLET_BENEFICIARY_SET, &gone, sizeof gone);
}

static void mark_gone(const wallet_book *book, const bank_wallet_beneficiary *beneficiary, bool end, model_result *result) {
    uint32_t used = model_used(book->n_payees, WALLET_PAYEES_CAP);
    uint32_t marked = 0;
    for (uint32_t index = 0; index < used && marked < WALLET_GONE_PER_PUT; index++) {
        const wallet_payee *payee = &book->payees[index];
        if (!end && memcmp(payee->account, beneficiary->account, BANK_ID_BYTES) >= 0) return;
        if ((payee->flags & BANK_BENEFICIARY_GONE) != 0) continue;
        if (memcmp(payee->account, beneficiary->prev_account, BANK_ID_BYTES) <= 0) continue;
        add_gone(result, payee);
        marked++;
    }
}

static bool payee_unchanged(const wallet_payee *payee, const bank_wallet_beneficiary *beneficiary) {
    if ((payee->flags & BANK_BENEFICIARY_GONE) != 0) return false;
    if ((payee->flags & BANK_BENEFICIARY_ARCHIVED) != (beneficiary->flags & BANK_BENEFICIARY_ARCHIVED)) return false;
    return payee->currency == beneficiary->currency && payee->iban_len == beneficiary->iban_len &&
           memcmp(payee->iban, beneficiary->iban, BANK_IBAN_MAX) == 0;
}

static void put_one(const wallet_book *book, const bank_wallet_beneficiary *beneficiary, model_result *result) {
    bank_wallet_beneficiary fact = *beneficiary;
    uint32_t place = 0;
    if (model_find_payee(book, beneficiary->account, &place)) {
        if (payee_unchanged(&book->payees[place], beneficiary)) return;
    } else if (model_used(book->n_payees, WALLET_PAYEES_CAP) == WALLET_PAYEES_CAP) {
        model_add_rejected(result, beneficiary->account, BANK_WALLET_COMMAND_PUT_BENEFICIARY, BANK_WALLET_REJECT_FULL);
        return;
    }
    memset(fact.prev_account, 0, BANK_ID_BYTES);
    model_add_fact(result, BANK_WALLET_BENEFICIARY_SET, &fact, sizeof fact);
}

void model_decide_beneficiary(const wallet_book *book, const bank_wallet_beneficiary *beneficiary, model_result *result) {
    bool end = wallet_model_zero(beneficiary->account, BANK_ID_BYTES);
    uint8_t problem = model_beneficiary_problem(beneficiary, BANK_BENEFICIARY_ARCHIVED);
    if (end) problem = wallet_model_zero(beneficiary->reserved, sizeof beneficiary->reserved) ? 0 : BANK_WALLET_REJECT_BAD_FIELD;
    if (problem != 0) {
        model_add_rejected(result, beneficiary->account, BANK_WALLET_COMMAND_PUT_BENEFICIARY, problem);
        return;
    }
    mark_gone(book, beneficiary, end, result);
    if (!end) put_one(book, beneficiary, result);
}
