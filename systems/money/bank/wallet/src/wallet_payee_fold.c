#include <string.h>

#include "systems/money/bank/wallet/src/wallet_glue.h"

static void payee_take(wallet_payee *payee, const bank_wallet_beneficiary *beneficiary) {
    memcpy(payee->account, beneficiary->account, BANK_ID_BYTES);
    memcpy(payee->iban, beneficiary->iban, sizeof payee->iban);
    payee->iban_len = beneficiary->iban_len;
    payee->currency = beneficiary->currency;
    payee->flags = (uint8_t)((payee->flags & WALLET_CUT_FLAGS) | (beneficiary->flags & WALLET_FACT_FLAGS));
}

static bool payee_insert(wallet_book *book, uint32_t place) {
    uint32_t used = wallet_payees_used(book);
    if (used >= WALLET_PAYEES_CAP) return false;
    memmove(&book->payees[place + 1u], &book->payees[place], (used - place) * sizeof book->payees[0]);
    memset(&book->payees[place], 0, sizeof book->payees[0]);
    book->n_payees = used + 1u;
    return true;
}

void wallet_book_on_beneficiary_set(wallet_book *book, const ev_head *head, const bank_wallet_beneficiary *event) {
    uint32_t place = 0;
    (void)head;
    if (wallet_account_zero(event->account) || wallet_beneficiary_problem(event, WALLET_FACT_FLAGS) != WALLET_NO_PROBLEM) {
        wallet_count_rejected(book);
        return;
    }
    if (!wallet_find_payee(book, event->account, &place) && !payee_insert(book, place)) {
        wallet_count_rejected(book);
        return;
    }
    payee_take(&book->payees[place], event);
}

static void text_take(char *text, uint8_t *length, const bank_wallet_name *name) {
    memset(text, 0, BANK_NAME_MAX);
    memcpy(text, name->text, name->len);
    *length = name->len;
}

static void cut_take(wallet_payee *payee, uint8_t cut_flag, const bank_wallet_name *name) {
    if ((name->flags & BANK_NAME_CUT) != 0) payee->flags = (uint8_t)(payee->flags | cut_flag);
    else payee->flags = (uint8_t)(payee->flags & (uint8_t)~cut_flag);
}

void wallet_book_on_beneficiary_named(wallet_book *book, const ev_head *head, const bank_wallet_name *event) {
    wallet_payee *payee;
    uint32_t place = 0;
    (void)head;
    if (wallet_name_problem(event) != WALLET_NO_PROBLEM || !wallet_find_payee(book, event->account, &place)) {
        wallet_count_rejected(book);
        return;
    }
    payee = &book->payees[place];
    if (event->field == BANK_NAME_FRIENDLY) {
        text_take(payee->friendly, &payee->friendly_len, event);
        cut_take(payee, BANK_BENEFICIARY_FRIENDLY_CUT, event);
    } else {
        text_take(payee->name, &payee->name_len, event);
        cut_take(payee, BANK_BENEFICIARY_NAME_CUT, event);
    }
}
