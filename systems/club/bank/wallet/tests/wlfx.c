#include <string.h>

#include "systems/club/bank/wallet/tests/wlfx.h"

static const uint8_t k_account_tail[CLUB_ID_BYTES - 2] = {0x4e, 0x11, 0x6a, 0x20, 0x8b, 0x33, 0x41,
                                                          0x7c, 0x90, 0x05, 0xd2, 0x5e, 0x18, 0x64};

static const char *const k_ibans[WLFX_IBANS] = {
    "BG95EXMP12341012345678", "DE40000011112222333344",          "NL71QQQQ0000004321",
    "GB72ZZZZ00000012345678", "FR94XMPL0000000123456789ABC",     "AT070000099999012345",
    "NO63XMPL0012345",        "MT10ZZZZ0000000000000000ABCDEF123",
};

static const ev_type_t *row_of(uint16_t type) {
    size_t row;
    for (row = 0; row < wallet_n_types; row++) {
        if (wallet_types[row].id == type) return &wallet_types[row];
    }
    return NULL;
}

void wlfx_reset(wlfx_run_t *run) { memset(run, 0, sizeof *run); }

ev_t wlfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, row_of(type), payload, bytes)) event.h.type = 0;
    event.h.corr = WLFX_CORR;
    event.h.mono_ms = WLFX_MONO_MS;
    return event;
}

static void keep(wlfx_run_t *run, const ev_t *fact) {
    wallet_fold(&run->slice, fact);
    if (run->n_log < WLFX_LOG_CAP) run->log[run->n_log++] = *fact;
}

unsigned wlfx_submit_event(wlfx_run_t *run, const ev_t *command) {
    const void *slices[1] = {&run->slice};
    rx_emit_t out = {run->facts, 0, WALLET_MAX_EMIT};
    unsigned index;
    wallet_react(slices, command, &out);
    if (out.n > WALLET_MAX_EMIT) return WLFX_OVERFLOW;
    run->n_facts = out.n;
    for (index = 0; index < out.n; index++) keep(run, &run->facts[index]);
    return out.n;
}

unsigned wlfx_submit(wlfx_run_t *run, uint16_t type, const void *payload, size_t bytes) {
    ev_t command = wlfx_ev(type, payload, bytes);
    return wlfx_submit_event(run, &command);
}

bool wlfx_replay_same(const wlfx_run_t *run, wallet_slice_t *replayed) {
    size_t index;
    memset(replayed, 0, sizeof *replayed);
    for (index = 0; index < run->n_log; index++) wallet_fold(replayed, &run->log[index]);
    return run->n_log < WLFX_LOG_CAP && memcmp(replayed, &run->slice, sizeof *replayed) == 0;
}

uint16_t wlfx_fact_type(const wlfx_run_t *run, unsigned index) {
    return index < run->n_facts ? run->facts[index].h.type : 0;
}

wallet_rejected_t wlfx_rejected(const wlfx_run_t *run) {
    wallet_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    if (run->n_facts == 0) return rejected;
    if (!ev_get(&run->facts[run->n_facts - 1u], row_of(WALLET_REJECTED), &rejected, sizeof rejected)) {
        memset(&rejected, 0, sizeof rejected);
    }
    return rejected;
}

uint8_t wlfx_reason(const wlfx_run_t *run) { return wlfx_rejected(run).reason; }

wallet_beneficiary_t wlfx_fact_beneficiary(const wlfx_run_t *run, unsigned index) {
    wallet_beneficiary_t beneficiary;
    memset(&beneficiary, 0, sizeof beneficiary);
    if (index >= run->n_facts ||
        !ev_get(&run->facts[index], row_of(WALLET_BENEFICIARY_SET), &beneficiary, sizeof beneficiary)) {
        memset(&beneficiary, 0, sizeof beneficiary);
    }
    return beneficiary;
}

wallet_balance_t wlfx_balance(uint64_t wallet, int64_t amount_cents, uint16_t currency, uint8_t primary) {
    wallet_balance_t balance;
    memset(&balance, 0, sizeof balance);
    balance.wallet = wallet;
    balance.amount_cents = amount_cents;
    balance.available_cents = amount_cents;
    balance.changed_utc = WLFX_TIME;
    balance.currency = currency;
    balance.primary = primary;
    return balance;
}

void wlfx_account(uint8_t account[CLUB_ID_BYTES], unsigned number) {
    memset(account, 0, CLUB_ID_BYTES);
    if (number == 0) return;
    account[0] = (uint8_t)(number >> 8);
    account[1] = (uint8_t)number;
    memcpy(account + 2, k_account_tail, sizeof k_account_tail);
}

const char *wlfx_iban(unsigned number) { return k_ibans[number % WLFX_IBANS]; }

wallet_beneficiary_t wlfx_beneficiary(unsigned number, unsigned prev_number, const char *iban) {
    wallet_beneficiary_t beneficiary;
    size_t len = strlen(iban);
    memset(&beneficiary, 0, sizeof beneficiary);
    wlfx_account(beneficiary.account, number);
    wlfx_account(beneficiary.prev_account, prev_number);
    memcpy(beneficiary.iban, iban, len < WALLET_IBAN_MAX ? len : WALLET_IBAN_MAX);
    beneficiary.iban_len = (uint8_t)len;
    beneficiary.currency = WLFX_EUR;
    return beneficiary;
}

wallet_beneficiary_t wlfx_end(unsigned prev_number) {
    wallet_beneficiary_t marker;
    memset(&marker, 0, sizeof marker);
    wlfx_account(marker.prev_account, prev_number);
    return marker;
}

wallet_name_t wlfx_name(unsigned number, uint8_t field, const char *text) {
    wallet_name_t name;
    size_t len = strlen(text);
    memset(&name, 0, sizeof name);
    wlfx_account(name.account, number);
    name.field = field;
    memcpy(name.text, text, len < WALLET_NAME_MAX ? len : WALLET_NAME_MAX);
    name.len = (uint8_t)len;
    return name;
}

wallet_txn_t wlfx_txn(unsigned number, int64_t created_utc, int64_t amount_cents) {
    wallet_txn_t txn;
    static const char text[] = "Test payout";
    memset(&txn, 0, sizeof txn);
    wlfx_account(txn.txn_id, number);
    txn.txn_id[15] = 0x7a;
    txn.created_utc = created_utc;
    txn.amount_cents = amount_cents;
    txn.balance_after_cents = 50000 + amount_cents;
    txn.wallet = WLFX_WALLET_EUR;
    txn.subtype = 3;
    txn.type = 2;
    memcpy(txn.text, text, sizeof text - 1u);
    txn.text_len = (uint8_t)(sizeof text - 1u);
    return txn;
}

unsigned wlfx_put_beneficiary(wlfx_run_t *run, const wallet_beneficiary_t *beneficiary) {
    return wlfx_submit(run, WALLET_PUT_BENEFICIARY, beneficiary, sizeof *beneficiary);
}

unsigned wlfx_put_name(wlfx_run_t *run, unsigned number, uint8_t field, const char *text) {
    wallet_name_t name = wlfx_name(number, field, text);
    return wlfx_submit(run, WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name);
}

unsigned wlfx_put_txn(wlfx_run_t *run, const wallet_txn_t *txn) {
    return wlfx_submit(run, WALLET_PUT_TXN, txn, sizeof *txn);
}

unsigned wlfx_put_balance(wlfx_run_t *run, const wallet_balance_t *balance) {
    return wlfx_submit(run, WALLET_PUT_BALANCE, balance, sizeof *balance);
}

unsigned wlfx_pull(wlfx_run_t *run, const unsigned *numbers, size_t count) {
    wallet_beneficiary_t beneficiary;
    unsigned prev = 0;
    unsigned facts = 0;
    size_t index;
    for (index = 0; index < count; index++) {
        beneficiary = wlfx_beneficiary(numbers[index], prev, wlfx_iban(numbers[index]));
        facts += wlfx_put_beneficiary(run, &beneficiary);
        prev = numbers[index];
    }
    beneficiary = wlfx_end(prev);
    return facts + wlfx_put_beneficiary(run, &beneficiary);
}

const wallet_payee_t *wlfx_payee(const wlfx_run_t *run, unsigned number) {
    uint8_t account[CLUB_ID_BYTES];
    wlfx_account(account, number);
    return wallet_payee(&run->slice, account);
}

bool wlfx_is(core_str_t text, const char *expected) {
    size_t len = strlen(expected);
    return text.len == len && (len == 0 || memcmp(text.ptr, expected, len) == 0);
}
