#include <string.h>

#include "systems/club/bank/wallet/src/wallet_internal.h"

static void payee_take(wallet_payee_t *payee, const wallet_beneficiary_t *beneficiary) {
    memcpy(payee->account, beneficiary->account, CLUB_ID_BYTES);
    memcpy(payee->iban, beneficiary->iban, sizeof payee->iban);
    payee->iban_len = beneficiary->iban_len;
    payee->currency = beneficiary->currency;
    payee->flags = (uint8_t)((payee->flags & WALLET_CUT_FLAGS) | (beneficiary->flags & WALLET_FACT_FLAGS));
}

static bool payee_insert(wallet_slice_t *wallet, uint32_t place) {
    uint32_t used = wallet_payees_used(wallet);
    if (used >= WALLET_BENEFICIARIES_CAP) return false;
    memmove(&wallet->payees[place + 1u], &wallet->payees[place], (used - place) * sizeof wallet->payees[0]);
    memset(&wallet->payees[place], 0, sizeof wallet->payees[0]);
    wallet->n_payees = used + 1u;
    return true;
}

void wallet_fold_beneficiary(wallet_slice_t *wallet, const ev_t *event) {
    wallet_beneficiary_t beneficiary;
    uint32_t place = 0;
    if (!ev_get(event, wallet_row(WALLET_BENEFICIARY_SET), &beneficiary, sizeof beneficiary) ||
        wallet_id_zero(beneficiary.account) ||
        wallet_beneficiary_problem(&beneficiary, WALLET_FACT_FLAGS) != WALLET_VALID) {
        wallet_count_rejected(wallet);
        return;
    }
    if (!wallet_find_payee(wallet, beneficiary.account, &place) && !payee_insert(wallet, place)) {
        wallet_count_rejected(wallet);
        return;
    }
    payee_take(&wallet->payees[place], &beneficiary);
}

static void text_take(char *text, uint8_t *len, const wallet_name_t *name) {
    memset(text, 0, WALLET_NAME_MAX);
    memcpy(text, name->text, name->len);
    *len = name->len;
}

static void cut_take(wallet_payee_t *payee, uint8_t cut_flag, const wallet_name_t *name) {
    if ((name->flags & WALLET_NAME_FLAG_CUT) != 0) {
        payee->flags = (uint8_t)(payee->flags | cut_flag);
    } else {
        payee->flags = (uint8_t)(payee->flags & (uint8_t)~cut_flag);
    }
}

void wallet_fold_name(wallet_slice_t *wallet, const ev_t *event) {
    wallet_name_t name;
    wallet_payee_t *payee;
    uint32_t place = 0;
    if (!ev_get(event, wallet_row(WALLET_BENEFICIARY_NAMED), &name, sizeof name) ||
        wallet_name_problem(&name) != WALLET_VALID || !wallet_find_payee(wallet, name.account, &place)) {
        wallet_count_rejected(wallet);
        return;
    }
    payee = &wallet->payees[place];
    if (name.field == WALLET_NAME_FRIENDLY) {
        text_take(payee->friendly, &payee->friendly_len, &name);
        cut_take(payee, WALLET_BENEFICIARY_FRIENDLY_CUT, &name);
    } else {
        text_take(payee->name, &payee->name_len, &name);
        cut_take(payee, WALLET_BENEFICIARY_NAME_CUT, &name);
    }
}
