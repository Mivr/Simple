#include <string.h>

#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/bank/wallet/wallet.h"
#include "tools/dump/old/src/dump_old_walk.h"

static bool sale_used(const void *item) {
    static const uint8_t zero[CLUB_ID_BYTES];
    return memcmp(((const cardpay_sale_t *)item)->sale_id, zero, CLUB_ID_BYTES) != 0;
}

static int sale_order(const void *left, const void *right) {
    return memcmp(((const cardpay_sale_t *)left)->sale_id, ((const cardpay_sale_t *)right)->sale_id, CLUB_ID_BYTES);
}

static void print_night(dump_old_writer *writer, const cardpay_night_t *night) {
    dump_old_begin(writer, "bank.card_night");
    dump_old_signed(writer, "night", night->night);
    dump_old_unsigned(writer, "sales", night->sales);
    dump_old_unsigned(writer, "other_sales", night->other_sales);
    dump_old_unsigned(writer, "not_counted", night->not_counted);
    dump_old_unsigned(writer, "refused", night->refused);
    dump_old_signed(writer, "amount", night->amount_cents);
    dump_old_signed(writer, "tip", night->tip_cents);
    dump_old_signed(writer, "other", night->other_cents);
    dump_old_signed(writer, "commission", night->commission_cents);
    dump_old_signed(writer, "not_counted_cents", night->not_counted_cents);
    dump_old_end(writer);
}

static void print_sale(dump_old_writer *writer, const cardpay_sale_t *sale) {
    dump_old_begin(writer, "bank.card_sale");
    dump_old_hex(writer, "id", sale->sale_id, CLUB_ID_BYTES);
    dump_old_signed(writer, "inserted", sale->ins_utc);
    dump_old_signed(writer, "night", sale->night);
    dump_old_signed(writer, "amount", sale->amount_cents);
    dump_old_signed(writer, "tip", sale->tip_cents);
    dump_old_signed(writer, "commission", sale->commission_cents);
    dump_old_unsigned(writer, "terminal", sale->terminal);
    dump_old_unsigned(writer, "status", sale->status);
    dump_old_unsigned(writer, "type", sale->type);
    dump_old_unsigned(writer, "flags", sale->flags);
    dump_old_end(writer);
}

static void print_card(dump_old_writer *writer, const cardpay_slice_t *slice) {
    size_t count = dump_old_clamp(slice->n_nights, CARDPAY_NIGHTS_CAP);
    dump_old_walk walk = {slice->kept, sizeof slice->kept[0], CARDPAY_KEPT_CAP, sale_used, sale_order};
    const void *sale = dump_old_walk_next(&walk, NULL);
    for (size_t index = 0; index < count && dump_old_status(writer) == DUMP_OLD_OK; index++) print_night(writer, &slice->nights[index]);
    while (sale != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_sale(writer, sale);
        sale = dump_old_walk_next(&walk, sale);
    }
    dump_old_begin(writer, "bank.card_counts");
    dump_old_unsigned(writer, "nights", slice->n_nights);
    dump_old_unsigned(writer, "kept", slice->n_kept);
    dump_old_signed(writer, "taken_up_to", slice->taken_up_to_utc);
    dump_old_signed(writer, "newest", slice->newest_utc);
    dump_old_signed(writer, "frozen_up_to", slice->frozen_up_to_night);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_end(writer);
}

static bool txn_used(const void *item) {
    (void)item;
    return true;
}

static int txn_order(const void *left, const void *right) {
    return memcmp(((const wallet_txn_t *)left)->txn_id, ((const wallet_txn_t *)right)->txn_id, CLUB_ID_BYTES);
}

static void print_wallet(dump_old_writer *writer, const wallet_balance_t *balance) {
    dump_old_begin(writer, "bank.wallet");
    dump_old_unsigned(writer, "wallet", balance->wallet);
    dump_old_signed(writer, "amount", balance->amount_cents);
    dump_old_signed(writer, "available", balance->available_cents);
    dump_old_signed(writer, "overdraft", balance->overdraft_cents);
    dump_old_signed(writer, "changed", balance->changed_utc);
    dump_old_unsigned(writer, "currency", balance->currency);
    dump_old_unsigned(writer, "primary", balance->primary);
    dump_old_end(writer);
}

static void print_payee(dump_old_writer *writer, const wallet_payee_t *payee) {
    dump_old_begin(writer, "bank.payee");
    dump_old_hex(writer, "account", payee->account, CLUB_ID_BYTES);
    dump_old_string(writer, "iban", wallet_payee_iban(payee));
    dump_old_unsigned(writer, "flags", payee->flags);
    dump_old_unsigned(writer, "currency", payee->currency);
    dump_old_string(writer, "name", wallet_payee_name(payee));
    dump_old_string(writer, "friendly", wallet_payee_friendly(payee));
    dump_old_end(writer);
}

static void print_txn(dump_old_writer *writer, const wallet_txn_t *txn) {
    size_t length = txn->text_len < WALLET_TXN_TEXT_MAX ? txn->text_len : WALLET_TXN_TEXT_MAX;
    dump_old_begin(writer, "bank.txn");
    dump_old_hex(writer, "id", txn->txn_id, CLUB_ID_BYTES);
    dump_old_signed(writer, "created", txn->created_utc);
    dump_old_signed(writer, "amount", txn->amount_cents);
    dump_old_signed(writer, "balance_after", txn->balance_after_cents);
    dump_old_unsigned(writer, "wallet", txn->wallet);
    dump_old_unsigned(writer, "subtype", txn->subtype);
    dump_old_unsigned(writer, "type", txn->type);
    dump_old_string(writer, "text", (core_str_t){txn->text, length});
    dump_old_end(writer);
}

static void print_txns(dump_old_writer *writer, const wallet_slice_t *slice) {
    dump_old_walk walk = {slice->txns, sizeof slice->txns[0], dump_old_clamp(slice->n_txns, WALLET_TXNS_CAP), txn_used, txn_order};
    const void *txn = dump_old_walk_next(&walk, NULL);
    while (txn != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_txn(writer, txn);
        txn = dump_old_walk_next(&walk, txn);
    }
}

static void print_purse(dump_old_writer *writer, const wallet_slice_t *slice) {
    size_t wallets = dump_old_clamp(slice->n_wallets, WALLET_WALLETS_CAP);
    size_t payees = dump_old_clamp(slice->n_payees, WALLET_BENEFICIARIES_CAP);
    for (size_t index = 0; index < wallets && dump_old_status(writer) == DUMP_OLD_OK; index++) print_wallet(writer, &slice->wallets[index]);
    for (size_t index = 0; index < payees && dump_old_status(writer) == DUMP_OLD_OK; index++) print_payee(writer, &slice->payees[index]);
    print_txns(writer, slice);
    dump_old_begin(writer, "bank.wallet_counts");
    dump_old_unsigned(writer, "wallets", slice->n_wallets);
    dump_old_unsigned(writer, "payees", slice->n_payees);
    dump_old_unsigned(writer, "txns", slice->n_txns);
    dump_old_signed(writer, "newest_txn", slice->newest_txn_utc);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_end(writer);
}

static void print_request(dump_old_writer *writer, const payreq_texts_t *texts, const payreq_record_t *record, uint32_t number) {
    size_t length = record->iban_len < WALLET_IBAN_MAX ? record->iban_len : WALLET_IBAN_MAX;
    dump_old_begin(writer, "bank.request");
    dump_old_unsigned(writer, "id", number);
    dump_old_unsigned(writer, "requested_by", record->requested_by);
    dump_old_signed(writer, "requested", record->requested_utc);
    dump_old_signed(writer, "amount", record->amount_cents);
    dump_old_signed(writer, "due_day", record->due_day);
    dump_old_signed(writer, "paid_day", record->paid_day);
    dump_old_unsigned(writer, "closed_by", record->closed_by);
    dump_old_signed(writer, "closed", record->closed_utc);
    dump_old_unsigned(writer, "status", record->status);
    dump_old_unsigned(writer, "paid_by", record->paid_by);
    dump_old_string(writer, "iban", (core_str_t){record->iban, length});
    dump_old_hex(writer, "txn", record->txn, CLUB_ID_BYTES);
    dump_old_string(writer, "reason", payreq_reason(texts, number));
    dump_old_end(writer);
}

static void print_requests(dump_old_writer *writer, const payreq_slice_t *slice, const payreq_texts_t *texts) {
    size_t count = dump_old_clamp(slice->n_requests, PAYREQ_CAP);
    for (uint32_t number = 1; number <= count && dump_old_status(writer) == DUMP_OLD_OK; number++) {
        print_request(writer, texts, payreq_get(slice, number), number);
    }
    dump_old_begin(writer, "bank.request_counts");
    dump_old_unsigned(writer, "requests", slice->n_requests);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_unsigned(writer, "refused", texts->n_refused);
    dump_old_end(writer);
}

void dump_old_bank(dump_old_writer *writer) {
    const cardpay_slice_t *card = dump_old_slice(writer, CARDPAY_SLICE, sizeof(cardpay_slice_t));
    const wallet_slice_t *purse = dump_old_slice(writer, WALLET_SLICE, sizeof(wallet_slice_t));
    const payreq_slice_t *requests = dump_old_slice(writer, PAYREQ_SLICE, sizeof(payreq_slice_t));
    const payreq_texts_t *texts = dump_old_slice(writer, PAYREQ_TEXTS_SLICE, sizeof(payreq_texts_t));
    if (card == NULL || purse == NULL || requests == NULL || texts == NULL) return;
    print_card(writer, card);
    print_purse(writer, purse);
    print_requests(writer, requests, texts);
}
