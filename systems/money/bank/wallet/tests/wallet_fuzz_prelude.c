#include <string.h>

#include "systems/money/bank/wallet/tests/wallet_fuzz.h"

static void fill_wallets(wallet_book *image) {
    for (unsigned index = 0; index < WALLET_WALLETS_CAP; index++) {
        image->wallets[index] = bench_balance((uint64_t)(index + 1u) * 100u, (int64_t)index, BENCH_EUR, 0);
    }
    image->n_wallets = WALLET_WALLETS_CAP;
}

static void fill_payees(wallet_book *image) {
    for (unsigned index = 0; index < WALLET_PAYEES_CAP; index++) {
        bank_wallet_beneficiary beneficiary = bench_beneficiary(index + 1u, 0, bench_iban(index));
        wallet_payee *payee = &image->payees[index];
        memcpy(payee->account, beneficiary.account, BANK_ID_BYTES);
        memcpy(payee->iban, beneficiary.iban, BANK_IBAN_MAX);
        payee->iban_len = beneficiary.iban_len;
        payee->currency = beneficiary.currency;
    }
    image->n_payees = WALLET_PAYEES_CAP;
}

static void fill_txns(wallet_book *image) {
    for (unsigned index = 0; index < WALLET_TXNS_CAP; index++) {
        image->txns[index] = bench_txn(index + 1u, BENCH_TIME + (int64_t)index, (int64_t)index);
    }
    image->n_txns = WALLET_TXNS_CAP;
    image->txn_next = UINT32_MAX;
}

void wallet_fuzz_prelude(wallet_book *image, const wallet_book *current, uint8_t selector) {
    unsigned pick = selector % FUZZ_PRELUDES;
    memcpy(image, current, sizeof *image);
    if (pick == 1) image->n_wallets = UINT32_MAX;
    if (pick == 2) image->n_payees = UINT32_MAX;
    if (pick == 3) {
        image->n_txns = UINT32_MAX;
        image->txn_next = UINT32_MAX;
    }
    if (pick == 4) fill_wallets(image);
    if (pick == 5) fill_payees(image);
    if (pick == 6) fill_txns(image);
    if (pick == 7) image->newest_txn_utc = INT64_MAX;
    if (pick == 8) image->n_rejected = UINT32_MAX;
}
