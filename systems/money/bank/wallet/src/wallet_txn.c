#include <string.h>

#include "systems/money/bank/wallet/src/wallet_glue.h"

void wallet_on_put_txn(const ev_view *view, const ev_head *head, const bank_wallet_txn *event, ev_out *out) {
    const wallet_book *book = wallet_read_book(view);
    uint32_t place = 0;
    uint8_t reason;
    (void)head;
    if (book == NULL) return;
    reason = wallet_txn_problem(event);
    if (reason != WALLET_NO_PROBLEM) {
        (void)wallet_reject(out, event->txn_id, BANK_WALLET_COMMAND_PUT_TXN, reason);
        return;
    }
    if (wallet_find_txn(book, event->txn_id, &place) && memcmp(&book->txns[place], event, sizeof *event) == 0) return;
    (void)wallet_emit_txn_set(out, event);
}

static void ring_put(wallet_book *book, const bank_wallet_txn *txn) {
    uint32_t slot = book->txn_next < WALLET_TXNS_CAP ? book->txn_next : 0;
    uint32_t used = wallet_txns_used(book);
    book->txns[slot] = *txn;
    book->txn_next = (slot + 1u) % WALLET_TXNS_CAP;
    book->n_txns = used < WALLET_TXNS_CAP ? used + 1u : used;
}

void wallet_book_on_txn_set(wallet_book *book, const ev_head *head, const bank_wallet_txn *event) {
    uint32_t place = 0;
    (void)head;
    if (wallet_txn_problem(event) != WALLET_NO_PROBLEM) {
        wallet_count_rejected(book);
        return;
    }
    if (wallet_find_txn(book, event->txn_id, &place)) book->txns[place] = *event;
    else ring_put(book, event);
    if (event->created_utc > book->newest_txn_utc) book->newest_txn_utc = event->created_utc;
}
