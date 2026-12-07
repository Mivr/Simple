#include <string.h>

#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static bool sale_used(const void *item) {
    static const uint8_t zero[BANK_ID_BYTES];
    return memcmp(((const bank_cardpay_sale *)item)->sale_id, zero, BANK_ID_BYTES) != 0;
}

static int sale_order(const void *left, const void *right) {
    return memcmp(((const bank_cardpay_sale *)left)->sale_id, ((const bank_cardpay_sale *)right)->sale_id, BANK_ID_BYTES);
}

static bool txn_used(const void *item) {
    return item != NULL;
}

static int txn_order(const void *left, const void *right) {
    return memcmp(((const bank_wallet_txn *)left)->txn_id, ((const bank_wallet_txn *)right)->txn_id, BANK_ID_BYTES);
}

static void print_night(dump_new_writer *writer, const money_bank_night *night) {
    dump_new_begin(writer, "bank.card_night");
    dump_new_signed(writer, "night", night->night);
    dump_new_unsigned(writer, "sales", night->sales);
    dump_new_unsigned(writer, "other_sales", night->other_sales);
    dump_new_unsigned(writer, "not_counted", night->not_counted);
    dump_new_unsigned(writer, "refused", night->refused);
    dump_new_signed(writer, "amount", night->amount_cents);
    dump_new_signed(writer, "tip", night->tip_cents);
    dump_new_signed(writer, "other", night->other_cents);
    dump_new_signed(writer, "commission", night->commission_cents);
    dump_new_signed(writer, "not_counted_cents", night->not_counted_cents);
    dump_new_end(writer);
}

static void print_sale(dump_new_writer *writer, const bank_cardpay_sale *sale) {
    dump_new_begin(writer, "bank.card_sale");
    dump_new_hex(writer, "id", sale->sale_id, BANK_ID_BYTES);
    dump_new_signed(writer, "inserted", sale->ins_utc);
    dump_new_signed(writer, "night", sale->night);
    dump_new_signed(writer, "amount", sale->amount_cents);
    dump_new_signed(writer, "tip", sale->tip_cents);
    dump_new_signed(writer, "commission", sale->commission_cents);
    dump_new_unsigned(writer, "terminal", sale->terminal);
    dump_new_unsigned(writer, "status", sale->status);
    dump_new_unsigned(writer, "type", sale->type);
    dump_new_unsigned(writer, "flags", sale->flags);
    dump_new_end(writer);
}

static void print_card_counts(dump_new_writer *writer, const money_bank_bank *bank) {
    dump_new_begin(writer, "bank.card_counts");
    dump_new_unsigned(writer, "nights", bank->n_nights);
    dump_new_unsigned(writer, "kept", bank->n_kept);
    dump_new_signed(writer, "taken_up_to", bank->taken_up_to_utc);
    dump_new_signed(writer, "newest", bank->newest_utc);
    dump_new_signed(writer, "frozen_up_to", bank->frozen_up_to_night);
    dump_new_unsigned(writer, "rejected", bank->n_rejected);
    dump_new_end(writer);
}

static void print_card(dump_new_writer *writer, const money_bank_bank *bank) {
    size_t count = dump_money_clamp(bank->n_nights, MONEY_BANK_NIGHTS_CAP);
    dump_money_walk walk = {bank->kept, sizeof bank->kept[0], MONEY_BANK_KEPT_CAP, sale_used, sale_order};
    const void *sale = dump_money_walk_next(&walk, NULL);
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) print_night(writer, &bank->night[index]);
    while (sale != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_sale(writer, sale);
        sale = dump_money_walk_next(&walk, sale);
    }
    print_card_counts(writer, bank);
}

static void print_wallet(dump_new_writer *writer, const bank_wallet_balance *balance) {
    dump_new_begin(writer, "bank.wallet");
    dump_new_unsigned(writer, "wallet", balance->wallet);
    dump_new_signed(writer, "amount", balance->amount_cents);
    dump_new_signed(writer, "available", balance->available_cents);
    dump_new_signed(writer, "overdraft", balance->overdraft_cents);
    dump_new_signed(writer, "changed", balance->changed_utc);
    dump_new_unsigned(writer, "currency", balance->currency);
    dump_new_unsigned(writer, "primary", balance->primary);
    dump_new_end(writer);
}

static void print_payee(dump_new_writer *writer, const wallet_payee *payee) {
    dump_new_begin(writer, "bank.payee");
    dump_new_hex(writer, "account", payee->account, BANK_ID_BYTES);
    dump_new_string(writer, "iban", wallet_payee_iban(payee));
    dump_new_unsigned(writer, "flags", payee->flags);
    dump_new_unsigned(writer, "currency", payee->currency);
    dump_new_string(writer, "name", wallet_payee_name(payee));
    dump_new_string(writer, "friendly", wallet_payee_friendly(payee));
    dump_new_end(writer);
}

static void print_txn(dump_new_writer *writer, const bank_wallet_txn *txn) {
    dump_new_begin(writer, "bank.txn");
    dump_new_hex(writer, "id", txn->txn_id, BANK_ID_BYTES);
    dump_new_signed(writer, "created", txn->created_utc);
    dump_new_signed(writer, "amount", txn->amount_cents);
    dump_new_signed(writer, "balance_after", txn->balance_after_cents);
    dump_new_unsigned(writer, "wallet", txn->wallet);
    dump_new_unsigned(writer, "subtype", txn->subtype);
    dump_new_unsigned(writer, "type", txn->type);
    dump_new_string(writer, "text", dump_money_bounded(txn->text, txn->text_len, BANK_TXN_TEXT_MAX));
    dump_new_end(writer);
}

static void print_txns(dump_new_writer *writer, const wallet_book *book) {
    dump_money_walk walk = {book->txns, sizeof book->txns[0], dump_money_clamp(book->n_txns, WALLET_TXNS_CAP), txn_used, txn_order};
    const void *txn = dump_money_walk_next(&walk, NULL);
    while (txn != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_txn(writer, txn);
        txn = dump_money_walk_next(&walk, txn);
    }
}

static void print_purse(dump_new_writer *writer, const wallet_book *book) {
    size_t wallets = dump_money_clamp(book->n_wallets, WALLET_WALLETS_CAP);
    size_t payees = dump_money_clamp(book->n_payees, WALLET_PAYEES_CAP);
    for (size_t index = 0; index < wallets && dump_new_status(writer) == DUMP_NEW_OK; index++) print_wallet(writer, &book->wallets[index]);
    for (size_t index = 0; index < payees && dump_new_status(writer) == DUMP_NEW_OK; index++) print_payee(writer, &book->payees[index]);
    print_txns(writer, book);
    dump_new_begin(writer, "bank.wallet_counts");
    dump_new_unsigned(writer, "wallets", book->n_wallets);
    dump_new_unsigned(writer, "payees", book->n_payees);
    dump_new_unsigned(writer, "txns", book->n_txns);
    dump_new_signed(writer, "newest_txn", book->newest_txn_utc);
    dump_new_unsigned(writer, "rejected", book->n_rejected);
    dump_new_end(writer);
}

void dump_money_bank(dump_new_writer *writer) {
    const money_bank_bank *bank = dump_new_state_of(writer, "money.bank", sizeof(money_bank_bank));
    const wallet_book *book = dump_new_state_of(writer, "bank.wallet", sizeof(wallet_book));
    if (bank == NULL || book == NULL) return;
    print_card(writer, bank);
    print_purse(writer, book);
}
