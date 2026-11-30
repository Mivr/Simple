#include "systems/club/bank/wallet/wallet.h"

static core_str_t wallet_no_text(void) {
    core_str_t empty = {0};
    return empty;
}

void wallet_fold(void *slice, const ev_t *event) {
    (void)slice;
    (void)event;
}

void wallet_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    (void)slices;
    (void)event;
    (void)out;
}

bool wallet_iban_ok(core_str_t iban) {
    (void)iban;
    return false;
}

bool wallet_id_from_text(core_str_t text, uint8_t account[CLUB_ID_BYTES]) {
    (void)text;
    (void)account;
    return false;
}

size_t wallet_id_to_text(const uint8_t account[CLUB_ID_BYTES], char *text, size_t cap) {
    (void)account;
    (void)text;
    (void)cap;
    return 0;
}

size_t wallet_balances(const wallet_slice_t *wallet, const wallet_balance_t **out, size_t cap) {
    (void)wallet;
    (void)out;
    (void)cap;
    return 0;
}

const wallet_balance_t *wallet_primary(const wallet_slice_t *wallet, uint16_t currency) {
    (void)wallet;
    (void)currency;
    return NULL;
}

const wallet_payee_t *wallet_payee(const wallet_slice_t *wallet, const uint8_t account[CLUB_ID_BYTES]) {
    (void)wallet;
    (void)account;
    return NULL;
}

const wallet_payee_t *wallet_payee_by_iban(const wallet_slice_t *wallet, core_str_t iban) {
    (void)wallet;
    (void)iban;
    return NULL;
}

size_t wallet_payees(const wallet_slice_t *wallet, bool with_archived, const wallet_payee_t **out, size_t cap) {
    (void)wallet;
    (void)with_archived;
    (void)out;
    (void)cap;
    return 0;
}

core_str_t wallet_payee_name(const wallet_payee_t *payee) {
    (void)payee;
    return wallet_no_text();
}

core_str_t wallet_payee_friendly(const wallet_payee_t *payee) {
    (void)payee;
    return wallet_no_text();
}

core_str_t wallet_payee_iban(const wallet_payee_t *payee) {
    (void)payee;
    return wallet_no_text();
}

uint32_t wallet_txn_count(const wallet_slice_t *wallet) {
    (void)wallet;
    return 0;
}

int64_t wallet_newest_txn_utc(const wallet_slice_t *wallet) {
    (void)wallet;
    return 0;
}

size_t wallet_txns_between(const wallet_slice_t *wallet, int64_t from_utc, int64_t to_utc, const wallet_txn_t **out,
                           size_t cap) {
    (void)wallet;
    (void)from_utc;
    (void)to_utc;
    (void)out;
    (void)cap;
    return 0;
}
