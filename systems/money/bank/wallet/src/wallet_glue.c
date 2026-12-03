#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/wallet/src/wallet_glue.h"

static void wallet_thunk_put_balance(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_wallet_balance event;
    memcpy(&event, payload, sizeof event);
    wallet_on_put_balance(view, head, &event, out);
}

static void wallet_thunk_put_beneficiary(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_wallet_beneficiary event;
    memcpy(&event, payload, sizeof event);
    wallet_on_put_beneficiary(view, head, &event, out);
}

static void wallet_thunk_put_beneficiary_name(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_wallet_name event;
    memcpy(&event, payload, sizeof event);
    wallet_on_put_beneficiary_name(view, head, &event, out);
}

static void wallet_thunk_put_txn(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_wallet_txn event;
    memcpy(&event, payload, sizeof event);
    wallet_on_put_txn(view, head, &event, out);
}

static void wallet_book_thunk_balance_set(void *state, const ev_head *head, const unsigned char *payload) {
    bank_wallet_balance event;
    memcpy(&event, payload, sizeof event);
    wallet_book_on_balance_set(state, head, &event);
}

static void wallet_book_thunk_beneficiary_set(void *state, const ev_head *head, const unsigned char *payload) {
    bank_wallet_beneficiary event;
    memcpy(&event, payload, sizeof event);
    wallet_book_on_beneficiary_set(state, head, &event);
}

static void wallet_book_thunk_beneficiary_named(void *state, const ev_head *head, const unsigned char *payload) {
    bank_wallet_name event;
    memcpy(&event, payload, sizeof event);
    wallet_book_on_beneficiary_named(state, head, &event);
}

static void wallet_book_thunk_txn_set(void *state, const ev_head *head, const unsigned char *payload) {
    bank_wallet_txn event;
    memcpy(&event, payload, sizeof event);
    wallet_book_on_txn_set(state, head, &event);
}

static void wallet_book_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    bank_wallet_rejected event;
    memcpy(&event, payload, sizeof event);
    wallet_book_on_rejected(state, head, &event);
}

static const ev_emit wallet_put_balance_emits[] = {
    {.kind = BANK_WALLET_BALANCE_SET, .most = 1, .entry = &bank_wallet_balance_set_entry},
    {.kind = BANK_WALLET_REJECTED, .most = 1, .entry = &bank_wallet_rejected_entry},
};

static const ev_emit wallet_put_beneficiary_emits[] = {
    {.kind = BANK_WALLET_BENEFICIARY_SET, .most = WALLET_PUT_EMITS_MAX, .entry = &bank_wallet_beneficiary_set_entry},
    {.kind = BANK_WALLET_REJECTED, .most = 1, .entry = &bank_wallet_rejected_entry},
};

static const ev_emit wallet_put_beneficiary_name_emits[] = {
    {.kind = BANK_WALLET_BENEFICIARY_NAMED, .most = 1, .entry = &bank_wallet_beneficiary_named_entry},
    {.kind = BANK_WALLET_REJECTED, .most = 1, .entry = &bank_wallet_rejected_entry},
};

static const ev_emit wallet_put_txn_emits[] = {
    {.kind = BANK_WALLET_TXN_SET, .most = 1, .entry = &bank_wallet_txn_set_entry},
    {.kind = BANK_WALLET_REJECTED, .most = 1, .entry = &bank_wallet_rejected_entry},
};

static const ev_handler wallet_handlers[] = {
    {.kind = BANK_WALLET_PUT_BALANCE, .least = sizeof(bank_wallet_balance), .entry = &bank_wallet_put_balance_entry,
     .handle = wallet_thunk_put_balance, .emits = wallet_put_balance_emits,
     .emit_count = sizeof wallet_put_balance_emits / sizeof wallet_put_balance_emits[0]},
    {.kind = BANK_WALLET_PUT_BENEFICIARY, .least = sizeof(bank_wallet_beneficiary),
     .entry = &bank_wallet_put_beneficiary_entry, .handle = wallet_thunk_put_beneficiary,
     .emits = wallet_put_beneficiary_emits,
     .emit_count = sizeof wallet_put_beneficiary_emits / sizeof wallet_put_beneficiary_emits[0]},
    {.kind = BANK_WALLET_PUT_BENEFICIARY_NAME, .least = sizeof(bank_wallet_name),
     .entry = &bank_wallet_put_beneficiary_name_entry, .handle = wallet_thunk_put_beneficiary_name,
     .emits = wallet_put_beneficiary_name_emits,
     .emit_count = sizeof wallet_put_beneficiary_name_emits / sizeof wallet_put_beneficiary_name_emits[0]},
    {.kind = BANK_WALLET_PUT_TXN, .least = sizeof(bank_wallet_txn), .entry = &bank_wallet_put_txn_entry,
     .handle = wallet_thunk_put_txn, .emits = wallet_put_txn_emits,
     .emit_count = sizeof wallet_put_txn_emits / sizeof wallet_put_txn_emits[0]},
};

static const ev_fold wallet_book_folds[] = {
    {.kind = BANK_WALLET_BALANCE_SET, .least = sizeof(bank_wallet_balance), .entry = &bank_wallet_balance_set_entry,
     .fold = wallet_book_thunk_balance_set},
    {.kind = BANK_WALLET_BENEFICIARY_SET, .least = sizeof(bank_wallet_beneficiary),
     .entry = &bank_wallet_beneficiary_set_entry, .fold = wallet_book_thunk_beneficiary_set},
    {.kind = BANK_WALLET_BENEFICIARY_NAMED, .least = sizeof(bank_wallet_name),
     .entry = &bank_wallet_beneficiary_named_entry, .fold = wallet_book_thunk_beneficiary_named},
    {.kind = BANK_WALLET_TXN_SET, .least = sizeof(bank_wallet_txn), .entry = &bank_wallet_txn_set_entry,
     .fold = wallet_book_thunk_txn_set},
    {.kind = BANK_WALLET_REJECTED, .least = sizeof(bank_wallet_rejected), .entry = &bank_wallet_rejected_entry,
     .fold = wallet_book_thunk_rejected},
};

static const ev_selector wallet_selectors[] = {
    {.name = "bank.wallet", .offset = offsetof(wallet_state, book), .bytes = sizeof(wallet_book),
     .folds = wallet_book_folds, .fold_count = sizeof wallet_book_folds / sizeof wallet_book_folds[0]},
};

static const ev_read wallet_reads[] = {
    {.selector = "bank.wallet", .bytes = sizeof(wallet_book)},
};

const ev_module wallet_module = {
    .name = "bank.wallet",
    .handlers = wallet_handlers,
    .handler_count = sizeof wallet_handlers / sizeof wallet_handlers[0],
    .reads = wallet_reads,
    .read_count = sizeof wallet_reads / sizeof wallet_reads[0],
    .selectors = wallet_selectors,
    .selector_count = sizeof wallet_selectors / sizeof wallet_selectors[0],
    .state_bytes = sizeof(wallet_state),
};

const wallet_book *wallet_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(wallet_book));
}

bool wallet_emit_balance_set(ev_out *out, const bank_wallet_balance *event) {
    unsigned char *payload = ev_reserve(out, BANK_WALLET_BALANCE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool wallet_emit_beneficiary_set(ev_out *out, const bank_wallet_beneficiary *event) {
    unsigned char *payload = ev_reserve(out, BANK_WALLET_BENEFICIARY_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool wallet_emit_beneficiary_named(ev_out *out, const bank_wallet_name *event) {
    unsigned char *payload = ev_reserve(out, BANK_WALLET_BENEFICIARY_NAMED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool wallet_emit_txn_set(ev_out *out, const bank_wallet_txn *event) {
    unsigned char *payload = ev_reserve(out, BANK_WALLET_TXN_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool wallet_emit_rejected(ev_out *out, const bank_wallet_rejected *event) {
    unsigned char *payload = ev_reserve(out, BANK_WALLET_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
