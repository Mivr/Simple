#include <string.h>

#include "systems/money/bank/wallet/tests/wallet_fuzz.h"

enum { ACCOUNTS = 10, AMOUNTS = 12, TIMES = 8, CURRENCIES = 7, FLAGS = 7, LENGTHS = 6, IBANS = 12, NAMES = 8 };

_Alignas(8) unsigned char wallet_fuzz_payload[FUZZ_PAYLOAD_CAP];

static const uint16_t input_kinds[4] = {BANK_WALLET_PUT_BALANCE, BANK_WALLET_PUT_BENEFICIARY,
                                        BANK_WALLET_PUT_BENEFICIARY_NAME, BANK_WALLET_PUT_TXN};

static const uint16_t fact_kinds[5] = {BANK_WALLET_BALANCE_SET, BANK_WALLET_BENEFICIARY_SET,
                                       BANK_WALLET_BENEFICIARY_NAMED, BANK_WALLET_TXN_SET, BANK_WALLET_REJECTED};

static const int64_t amounts[AMOUNTS] = {0, 1, -1, 2000000000, -2000000000, 2000000001, -2000000001, INT64_MAX,
                                         INT64_MIN, 12345, INT64_MAX - 1, INT64_MIN + 1};

static const int64_t times[TIMES] = {INT64_MIN, -1, 0, 1, 1795000000, 1795003600, INT64_MAX - 1, INT64_MAX};

static const uint16_t currencies[CURRENCIES] = {0, 1, 975, 978, 999, 1000, 65535};

static const uint8_t flag_values[FLAGS] = {0, 1, 2, 3, 4, 8, 255};

static const uint8_t lengths[LENGTHS] = {0, 1, 20, 21, 52, 255};

static const char *const ibans[IBANS] = {
    "BG95EXMP12341012345678", "DE40000011112222333344", "NL71QQQQ0000004321", "NO63XMPL0012345",
    "BG96EXMP12341012345678", "bg95EXMP12341012345678", "NO63XMPL001234", "LC65QQQQ000000000000000000000000000",
    "MT10ZZZZ0000000000000000ABCDEF123", "BG95 EXMP1234101234567", "", "AT070000099999012345"};

static const char *const names[NAMES] = {"Example Ice Ltd", "", "Sound rental", "bad\037byte",
                                         "\xd0\x9f\xd1\x80\xd0\xb8", "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz",
                                         "Ice", "Ice supplier Ltd"};

typedef struct stream {
    uint32_t state;
} stream;

static uint32_t next(stream *source) {
    source->state ^= source->state << 13;
    source->state ^= source->state >> 17;
    source->state ^= source->state << 5;
    return source->state;
}

static stream stream_of(const uint8_t *seed) {
    stream source = {2166136261u};
    for (size_t index = 0; index < FUZZ_SEED_BYTES; index++) source.state = (source.state ^ seed[index]) * 16777619u;
    if (source.state == 0) source.state = 1;
    return source;
}

uint16_t wallet_fuzz_kind_of(uint8_t selector, bool input) {
    return input ? input_kinds[selector % 4u] : fact_kinds[selector % 5u];
}

int64_t wallet_fuzz_time(uint8_t selector) {
    return times[selector % TIMES];
}

static void account_of(uint8_t *account, uint8_t selector) {
    unsigned pick = selector % ACCOUNTS;
    memset(account, pick == 1 ? 0xFF : 0, BANK_ID_BYTES);
    if (pick >= 2) wallet_bench_account(account, pick - 1u);
}

static void put_text(char *field, size_t cap, const char *text) {
    size_t length = strlen(text);
    memset(field, 0, cap);
    memcpy(field, text, length < cap ? length : cap);
}

static uint8_t text_length(const char *text, size_t cap) {
    size_t length = 0;
    while (length < cap && text[length] != '\0') length++;
    return (uint8_t)length;
}

static uint32_t build_balance(const uint8_t *seed, stream *source) {
    bank_wallet_balance balance = {.wallet = seed[2] % 7u == 0 ? 0 : (uint64_t)(seed[2] % 7u) * 100u,
                                   .amount_cents = amounts[next(source) % AMOUNTS],
                                   .available_cents = amounts[next(source) % AMOUNTS],
                                   .overdraft_cents = amounts[next(source) % AMOUNTS],
                                   .changed_utc = times[next(source) % TIMES],
                                   .currency = currencies[next(source) % CURRENCIES],
                                   .primary = (uint8_t)(next(source) % 4u)};
    if (next(source) % 3u == 0) balance.available_cents = balance.amount_cents;
    if (seed[3] == 0xFF) balance.reserved[next(source) % 5u] = 1;
    memcpy(wallet_fuzz_payload, &balance, sizeof balance);
    return sizeof balance;
}

static uint32_t build_beneficiary(const uint8_t *seed, stream *source) {
    bank_wallet_beneficiary beneficiary;
    const char *iban = ibans[next(source) % IBANS];
    memset(&beneficiary, 0, sizeof beneficiary);
    account_of(beneficiary.account, seed[2]);
    account_of(beneficiary.prev_account, seed[3]);
    put_text(beneficiary.iban, BANK_IBAN_MAX, iban);
    beneficiary.iban_len = (uint8_t)strlen(iban);
    if (next(source) % 6u == 0) beneficiary.iban_len = lengths[next(source) % LENGTHS];
    beneficiary.flags = flag_values[next(source) % FLAGS];
    beneficiary.currency = currencies[next(source) % CURRENCIES];
    if (seed[4] == 0xFF) beneficiary.reserved[next(source) % 2u] = 1;
    memcpy(wallet_fuzz_payload, &beneficiary, sizeof beneficiary);
    return sizeof beneficiary;
}

static uint32_t build_name(const uint8_t *seed, stream *source) {
    bank_wallet_name name;
    const char *text = names[next(source) % NAMES];
    memset(&name, 0, sizeof name);
    account_of(name.account, seed[2]);
    name.field = (uint8_t)(next(source) % 4u);
    name.flags = (uint8_t)(next(source) % 3u);
    put_text(name.text, BANK_NAME_MAX, text);
    name.len = (uint8_t)strlen(text);
    if (name.len > BANK_NAME_MAX) name.len = BANK_NAME_MAX;
    if (next(source) % 6u == 0) name.len = lengths[next(source) % LENGTHS];
    if (seed[3] % 8u == 0) name.text[BANK_NAME_MAX - 1u] = 'Q';
    if (seed[4] == 0xFF) name.reserved = 1;
    memcpy(wallet_fuzz_payload, &name, sizeof name);
    return sizeof name;
}

static uint32_t build_txn(const uint8_t *seed, stream *source) {
    bank_wallet_txn txn;
    memset(&txn, 0, sizeof txn);
    account_of(txn.txn_id, seed[2]);
    txn.created_utc = times[next(source) % TIMES];
    txn.amount_cents = amounts[next(source) % AMOUNTS];
    txn.balance_after_cents = amounts[next(source) % AMOUNTS];
    txn.wallet = seed[3];
    txn.subtype = (uint16_t)next(source);
    txn.type = (uint8_t)next(source);
    put_text(txn.text, BANK_TXN_TEXT_MAX, names[next(source) % NAMES]);
    txn.text_len = text_length(txn.text, BANK_TXN_TEXT_MAX);
    if (next(source) % 6u == 0) txn.text_len = lengths[next(source) % LENGTHS];
    memcpy(wallet_fuzz_payload, &txn, sizeof txn);
    return sizeof txn;
}

static uint32_t build_rejected(const uint8_t *seed, stream *source) {
    bank_wallet_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    account_of(rejected.record, seed[2]);
    rejected.command = (uint16_t)(1u + next(source) % 4u);
    rejected.reason = (uint8_t)(1u + next(source) % 6u);
    memcpy(wallet_fuzz_payload, &rejected, sizeof rejected);
    return sizeof rejected;
}

uint32_t wallet_fuzz_build(uint16_t kind, const uint8_t *seed) {
    stream source = stream_of(seed);
    memset(wallet_fuzz_payload, 0, sizeof wallet_fuzz_payload);
    if (kind == BANK_WALLET_PUT_BALANCE || kind == BANK_WALLET_BALANCE_SET) return build_balance(seed, &source);
    if (kind == BANK_WALLET_PUT_BENEFICIARY || kind == BANK_WALLET_BENEFICIARY_SET) return build_beneficiary(seed, &source);
    if (kind == BANK_WALLET_PUT_BENEFICIARY_NAME || kind == BANK_WALLET_BENEFICIARY_NAMED) return build_name(seed, &source);
    if (kind == BANK_WALLET_PUT_TXN || kind == BANK_WALLET_TXN_SET) return build_txn(seed, &source);
    return build_rejected(seed, &source);
}
