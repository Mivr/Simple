#ifndef WALLET_TESTS_WLFX_H
#define WALLET_TESTS_WLFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/bank/wallet/wallet.h"

enum {
    WLFX_LOG_CAP = 8448,
    WLFX_OVERFLOW = 1000,
    WLFX_CORR = 4242,
    WLFX_MONO_MS = 918273,
    WLFX_EUR = 978,
    WLFX_BGN = 975,
    WLFX_IBANS = 8,
    WLFX_TIME = 1795000000,
    WLFX_WALLET_EUR = 4100123,
    WLFX_WALLET_BGN = 4100456
};

typedef struct {
    wallet_slice_t slice;
    ev_t facts[WALLET_MAX_EMIT];
    unsigned n_facts;
    ev_t log[WLFX_LOG_CAP];
    size_t n_log;
} wlfx_run_t;

void wlfx_reset(wlfx_run_t *run);
ev_t wlfx_ev(uint16_t type, const void *payload, size_t bytes);
unsigned wlfx_submit(wlfx_run_t *run, uint16_t type, const void *payload, size_t bytes);
unsigned wlfx_submit_event(wlfx_run_t *run, const ev_t *command);
bool wlfx_replay_same(const wlfx_run_t *run, wallet_slice_t *replayed);

uint16_t wlfx_fact_type(const wlfx_run_t *run, unsigned index);
uint8_t wlfx_reason(const wlfx_run_t *run);
wallet_rejected_t wlfx_rejected(const wlfx_run_t *run);
wallet_beneficiary_t wlfx_fact_beneficiary(const wlfx_run_t *run, unsigned index);

wallet_balance_t wlfx_balance(uint64_t wallet, int64_t amount_cents, uint16_t currency, uint8_t primary);
void wlfx_account(uint8_t account[CLUB_ID_BYTES], unsigned number);
const char *wlfx_iban(unsigned number);
wallet_beneficiary_t wlfx_beneficiary(unsigned number, unsigned prev_number, const char *iban);
wallet_beneficiary_t wlfx_end(unsigned prev_number);
wallet_name_t wlfx_name(unsigned number, uint8_t field, const char *text);
wallet_txn_t wlfx_txn(unsigned number, int64_t created_utc, int64_t amount_cents);

unsigned wlfx_put_beneficiary(wlfx_run_t *run, const wallet_beneficiary_t *beneficiary);
unsigned wlfx_put_name(wlfx_run_t *run, unsigned number, uint8_t field, const char *text);
unsigned wlfx_put_txn(wlfx_run_t *run, const wallet_txn_t *txn);
unsigned wlfx_put_balance(wlfx_run_t *run, const wallet_balance_t *balance);
unsigned wlfx_pull(wlfx_run_t *run, const unsigned *numbers, size_t count);

const wallet_payee_t *wlfx_payee(const wlfx_run_t *run, unsigned number);
bool wlfx_is(core_str_t text, const char *expected);
#endif
