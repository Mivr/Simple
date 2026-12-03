#include <string.h>

#include "systems/money/bank/wallet/src/wallet_glue.h"

static bool balance_same(const bank_wallet_balance *stored, const bank_wallet_balance *given) {
    return stored->amount_cents == given->amount_cents && stored->available_cents == given->available_cents &&
           stored->overdraft_cents == given->overdraft_cents && stored->currency == given->currency &&
           stored->primary == given->primary;
}

void wallet_on_put_balance(const ev_view *view, const ev_head *head, const bank_wallet_balance *event, ev_out *out) {
    const wallet_book *book = wallet_read_book(view);
    uint32_t place = 0;
    uint8_t reason;
    bool known;
    (void)head;
    if (book == NULL) return;
    reason = wallet_balance_problem(event);
    known = wallet_find_balance(book, event->wallet, &place);
    if (reason == WALLET_NO_PROBLEM && !known && wallet_wallets_used(book) >= WALLET_WALLETS_CAP) {
        reason = BANK_WALLET_REJECT_FULL;
    }
    if (reason != WALLET_NO_PROBLEM) {
        (void)wallet_reject(out, NULL, BANK_WALLET_COMMAND_PUT_BALANCE, reason);
        return;
    }
    if (known && balance_same(&book->wallets[place], event)) return;
    (void)wallet_emit_balance_set(out, event);
}

void wallet_book_on_balance_set(wallet_book *book, const ev_head *head, const bank_wallet_balance *event) {
    uint32_t used = wallet_wallets_used(book);
    uint32_t place = 0;
    (void)head;
    if (wallet_balance_problem(event) != WALLET_NO_PROBLEM) {
        wallet_count_rejected(book);
        return;
    }
    if (wallet_find_balance(book, event->wallet, &place)) {
        book->wallets[place] = *event;
        return;
    }
    if (used >= WALLET_WALLETS_CAP) {
        wallet_count_rejected(book);
        return;
    }
    memmove(&book->wallets[place + 1u], &book->wallets[place], (used - place) * sizeof book->wallets[0]);
    book->wallets[place] = *event;
    book->n_wallets = used + 1u;
}
