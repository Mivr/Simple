#ifndef SYSTEMS_MONEY_BANK_WALLET_SRC_WALLET_GLUE_H
#define SYSTEMS_MONEY_BANK_WALLET_SRC_WALLET_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/bank/wallet/wallet.h"

enum {
    WALLET_NO_PROBLEM = 0,
    WALLET_PUT_FLAGS = BANK_BENEFICIARY_ARCHIVED,
    WALLET_FACT_FLAGS = BANK_BENEFICIARY_ARCHIVED | BANK_BENEFICIARY_GONE,
    WALLET_CUT_FLAGS = BANK_BENEFICIARY_NAME_CUT | BANK_BENEFICIARY_FRIENDLY_CUT,
    WALLET_TEXT_LOWEST = 0x20
};

const wallet_book *wallet_read_book(const ev_view *view);

bool wallet_emit_balance_set(ev_out *out, const bank_wallet_balance *event);
bool wallet_emit_beneficiary_set(ev_out *out, const bank_wallet_beneficiary *event);
bool wallet_emit_beneficiary_named(ev_out *out, const bank_wallet_name *event);
bool wallet_emit_txn_set(ev_out *out, const bank_wallet_txn *event);
bool wallet_emit_rejected(ev_out *out, const bank_wallet_rejected *event);

void wallet_on_put_balance(const ev_view *view, const ev_head *head, const bank_wallet_balance *event, ev_out *out);
void wallet_on_put_beneficiary(const ev_view *view, const ev_head *head, const bank_wallet_beneficiary *event, ev_out *out);
void wallet_on_put_beneficiary_name(const ev_view *view, const ev_head *head, const bank_wallet_name *event, ev_out *out);
void wallet_on_put_txn(const ev_view *view, const ev_head *head, const bank_wallet_txn *event, ev_out *out);

void wallet_book_on_balance_set(wallet_book *book, const ev_head *head, const bank_wallet_balance *event);
void wallet_book_on_beneficiary_set(wallet_book *book, const ev_head *head, const bank_wallet_beneficiary *event);
void wallet_book_on_beneficiary_named(wallet_book *book, const ev_head *head, const bank_wallet_name *event);
void wallet_book_on_txn_set(wallet_book *book, const ev_head *head, const bank_wallet_txn *event);
void wallet_book_on_rejected(wallet_book *book, const ev_head *head, const bank_wallet_rejected *event);

bool wallet_bytes_zero(const void *bytes, size_t count);
bool wallet_account_zero(const uint8_t account[BANK_ID_BYTES]);
int wallet_account_order(const uint8_t left[BANK_ID_BYTES], const uint8_t right[BANK_ID_BYTES]);
int wallet_text_order(core_str_t left, core_str_t right);

uint8_t wallet_balance_problem(const bank_wallet_balance *balance);
uint8_t wallet_beneficiary_problem(const bank_wallet_beneficiary *beneficiary, uint8_t allowed_flags);
uint8_t wallet_name_problem(const bank_wallet_name *name);
uint8_t wallet_txn_problem(const bank_wallet_txn *txn);

uint32_t wallet_wallets_used(const wallet_book *book);
uint32_t wallet_payees_used(const wallet_book *book);
uint32_t wallet_txns_used(const wallet_book *book);
bool wallet_find_balance(const wallet_book *book, uint64_t wallet, uint32_t *place);
bool wallet_find_payee(const wallet_book *book, const uint8_t account[BANK_ID_BYTES], uint32_t *place);
bool wallet_find_txn(const wallet_book *book, const uint8_t txn_id[BANK_ID_BYTES], uint32_t *place);
core_str_t wallet_payee_text(const wallet_payee *payee, uint8_t field);

bool wallet_reject(ev_out *out, const uint8_t *record, uint8_t command, uint8_t reason);
void wallet_count_rejected(wallet_book *book);
bool wallet_mark_gone(ev_out *out, const wallet_book *book, const uint8_t *above, const uint8_t *below);

#endif
