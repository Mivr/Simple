#ifndef WALLET_SRC_INTERNAL_H
#define WALLET_SRC_INTERNAL_H

#include "systems/club/bank/wallet/wallet.h"

enum { WALLET_VALID = 0 };

enum {
    WALLET_COMMAND_FLAGS = WALLET_BENEFICIARY_ARCHIVED,
    WALLET_FACT_FLAGS = WALLET_BENEFICIARY_ARCHIVED | WALLET_BENEFICIARY_GONE,
    WALLET_CUT_FLAGS = WALLET_BENEFICIARY_NAME_CUT | WALLET_BENEFICIARY_FRIENDLY_CUT,
    WALLET_CURRENCY_MAX = 999,
    WALLET_TEXT_LOWEST = 0x20
};

typedef struct {
    const wallet_slice_t *wallet;
    const ev_t *command;
    rx_emit_t *out;
} wallet_ctx_t;

const ev_type_t *wallet_row(uint16_t type);

bool wallet_bytes_zero(const void *bytes, size_t len);
bool wallet_id_zero(const uint8_t account[CLUB_ID_BYTES]);
int wallet_id_order(const uint8_t left[CLUB_ID_BYTES], const uint8_t right[CLUB_ID_BYTES]);
int wallet_text_order(core_str_t left, core_str_t right);

uint8_t wallet_balance_problem(const wallet_balance_t *balance);
uint8_t wallet_beneficiary_problem(const wallet_beneficiary_t *beneficiary, uint8_t allowed_flags);
uint8_t wallet_name_problem(const wallet_name_t *name);
uint8_t wallet_txn_problem(const wallet_txn_t *txn);

uint32_t wallet_wallets_used(const wallet_slice_t *wallet);
uint32_t wallet_payees_used(const wallet_slice_t *wallet);
uint32_t wallet_txns_used(const wallet_slice_t *wallet);
bool wallet_find_balance(const wallet_slice_t *wallet, uint64_t wallet_id, uint32_t *place);
bool wallet_find_payee(const wallet_slice_t *wallet, const uint8_t account[CLUB_ID_BYTES], uint32_t *place);
bool wallet_find_txn(const wallet_slice_t *wallet, const uint8_t txn_id[CLUB_ID_BYTES], uint32_t *place);
core_str_t wallet_payee_text(const wallet_payee_t *payee, uint8_t field);

void wallet_emit(const wallet_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes);
void wallet_reject(const wallet_ctx_t *ctx, const uint8_t record[CLUB_ID_BYTES], uint8_t reason);
void wallet_react_beneficiary(const wallet_ctx_t *ctx);

void wallet_fold_beneficiary(wallet_slice_t *wallet, const ev_t *event);
void wallet_fold_name(wallet_slice_t *wallet, const ev_t *event);
void wallet_count_rejected(wallet_slice_t *wallet);
#endif
