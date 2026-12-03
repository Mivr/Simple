#include <string.h>

#include "systems/money/bank/wallet/src/wallet_glue.h"

bool wallet_reject(ev_out *out, const uint8_t *record, uint8_t command, uint8_t reason) {
    bank_wallet_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    if (record != NULL) memcpy(rejected.record, record, BANK_ID_BYTES);
    rejected.command = command;
    rejected.reason = reason;
    return wallet_emit_rejected(out, &rejected);
}

void wallet_count_rejected(wallet_book *book) {
    if (book->n_rejected < UINT32_MAX) book->n_rejected++;
}

void wallet_book_on_rejected(wallet_book *book, const ev_head *head, const bank_wallet_rejected *event) {
    (void)head;
    (void)event;
    wallet_count_rejected(book);
}
