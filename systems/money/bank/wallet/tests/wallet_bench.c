#include <string.h>

#include "systems/money/bank/wallet/tests/wallet_bench.h"

enum { AREA_BYTES = 65536, STEP_BYTES = 16384, JOURNAL_BYTES = 8388608, MICROSECONDS = 1000000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static wallet_state instance_state;
static wallet_state image;
static wallet_state before;
static evtest_kit kit;
static bool refusing;
static int64_t step_time_us = (int64_t)BENCH_NOW * MICROSECONDS;

static const uint8_t account_tail[BANK_ID_BYTES - 2] = {0x4e, 0x11, 0x6a, 0x20, 0x8b, 0x33, 0x41,
                                                        0x7c, 0x90, 0x05, 0xd2, 0x5e, 0x18, 0x64};

static const char *const ibans[BENCH_IBANS] = {
    "BG95EXMP12341012345678", "DE40000011112222333344", "NL71QQQQ0000004321", "GB72ZZZZ00000012345678",
    "FR94XMPL0000000123456789ABC", "AT070000099999012345", "NO63XMPL0012345", "MT10ZZZZ0000000000000000ABCDEF123",
};

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, BANK_WALLET_PUT_BALANCE, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = BANK_WALLET_BALANCE_SET, .least = sizeof(bank_wallet_balance), .entry = &bank_wallet_balance_set_entry,
     .handle = refuser_on_fact},
    {.kind = BANK_WALLET_BENEFICIARY_SET, .least = sizeof(bank_wallet_beneficiary),
     .entry = &bank_wallet_beneficiary_set_entry, .handle = refuser_on_fact},
    {.kind = BANK_WALLET_TXN_SET, .least = sizeof(bank_wallet_txn), .entry = &bank_wallet_txn_set_entry,
     .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "bank.refuser", .handlers = refuser_handlers, .handler_count = 3};

static const ev_instance instances[] = {
    {.module = &wallet_module, .state = &instance_state, .state_bytes = sizeof instance_state},
    {.module = &refuser_module},
};

static const ev_subsystem subsystem = {.name = "bank", .catalog = &bank_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {BANK_WALLET_PUT_BALANCE, &bank_wallet_put_balance_entry},
    {BANK_WALLET_PUT_BENEFICIARY, &bank_wallet_put_beneficiary_entry},
    {BANK_WALLET_PUT_BENEFICIARY_NAME, &bank_wallet_put_beneficiary_name_entry},
    {BANK_WALLET_PUT_TXN, &bank_wallet_put_txn_entry},
};

bool wallet_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "bank.wallet", .area = area,
                            .area_bytes = sizeof area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    refusing = false;
    step_time_us = (int64_t)BENCH_NOW * MICROSECONDS;
    memset(&image, 0, sizeof image);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *wallet_bench_kit(void) {
    return &kit;
}

const wallet_book *wallet_bench_book(void) {
    return &instance_state.book;
}

wallet_book *wallet_bench_image(void) {
    return &image.book;
}

bool wallet_bench_preset(void) {
    return evtest_kit_preset(&kit, "bank.wallet", &image.book, sizeof image.book) == EVTEST_OK;
}

void wallet_bench_refusing(bool value) {
    refusing = value;
}

void wallet_bench_set_time(int64_t time_us) {
    step_time_us = time_us;
}

int64_t wallet_bench_step_time(void) {
    return step_time_us;
}

evtest_rc wallet_bench_send(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = step_time_us, .stored = true};
    return evtest_kit_step(&kit, &event);
}

bool wallet_bench_fold_stored(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = step_time_us, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool bench_refold_same(void) {
    memcpy(&before, &instance_state, sizeof before);
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    return memcmp(&before, &instance_state, sizeof before) == 0;
}

uint32_t wallet_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

static const unsigned char *output_of(uint32_t index, ev_head *head) {
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, head, &payload)) return NULL;
    return payload;
}

uint16_t wallet_bench_kind(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? BENCH_NO_KIND : head.kind;
}

int64_t wallet_bench_time(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? INT64_MIN : head.time_us;
}

const unsigned char *wallet_bench_payload(uint32_t index) {
    ev_head head;
    return output_of(index, &head);
}

uint32_t wallet_bench_length(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? UINT32_MAX : head.len;
}

bank_wallet_rejected wallet_bench_rejected(void) {
    bank_wallet_rejected rejected;
    uint32_t last = wallet_bench_outputs() - 1u;
    memset(&rejected, 0, sizeof rejected);
    if (wallet_bench_outputs() == 0 || wallet_bench_kind(last) != BANK_WALLET_REJECTED || wallet_bench_length(last) != sizeof rejected) {
        return rejected;
    }
    memcpy(&rejected, wallet_bench_payload(last), sizeof rejected);
    return rejected;
}

uint8_t wallet_bench_reason(void) {
    return wallet_bench_rejected().reason;
}

bank_wallet_beneficiary bench_fact_beneficiary(uint32_t index) {
    bank_wallet_beneficiary beneficiary;
    memset(&beneficiary, 0, sizeof beneficiary);
    if (wallet_bench_kind(index) == BANK_WALLET_BENEFICIARY_SET && wallet_bench_length(index) == sizeof beneficiary) {
        memcpy(&beneficiary, wallet_bench_payload(index), sizeof beneficiary);
    }
    return beneficiary;
}

bool wallet_bench_only_kind(uint16_t kind) {
    return wallet_bench_outputs() == 1 && wallet_bench_kind(0) == kind;
}

bool wallet_bench_only_rejected(uint8_t command, uint8_t reason) {
    bank_wallet_rejected rejected = wallet_bench_rejected();
    return wallet_bench_only_kind(BANK_WALLET_REJECTED) && rejected.command == command && rejected.reason == reason;
}

void wallet_bench_account(uint8_t account[BANK_ID_BYTES], uint32_t number) {
    memset(account, 0, BANK_ID_BYTES);
    if (number == 0) return;
    account[0] = (uint8_t)(number >> 8);
    account[1] = (uint8_t)number;
    memcpy(account + 2, account_tail, sizeof account_tail);
}

const char *bench_iban(unsigned number) {
    return ibans[number % BENCH_IBANS];
}

bank_wallet_balance bench_balance(uint64_t wallet, int64_t amount_cents, uint16_t currency, uint8_t primary) {
    bank_wallet_balance balance;
    memset(&balance, 0, sizeof balance);
    balance.wallet = wallet;
    balance.amount_cents = amount_cents;
    balance.available_cents = amount_cents;
    balance.changed_utc = BENCH_TIME;
    balance.currency = currency;
    balance.primary = primary;
    return balance;
}

bank_wallet_beneficiary bench_beneficiary(unsigned number, unsigned previous, const char *iban) {
    bank_wallet_beneficiary beneficiary;
    size_t length = strlen(iban);
    memset(&beneficiary, 0, sizeof beneficiary);
    wallet_bench_account(beneficiary.account, number);
    wallet_bench_account(beneficiary.prev_account, previous);
    memcpy(beneficiary.iban, iban, length < BANK_IBAN_MAX ? length : BANK_IBAN_MAX);
    beneficiary.iban_len = (uint8_t)length;
    beneficiary.currency = BENCH_EUR;
    return beneficiary;
}

bank_wallet_beneficiary wallet_bench_end(uint32_t previous) {
    bank_wallet_beneficiary marker;
    memset(&marker, 0, sizeof marker);
    wallet_bench_account(marker.prev_account, previous);
    return marker;
}

bank_wallet_name bench_name(unsigned number, uint8_t field, const char *text) {
    bank_wallet_name name;
    size_t length = strlen(text);
    memset(&name, 0, sizeof name);
    wallet_bench_account(name.account, number);
    name.field = field;
    memcpy(name.text, text, length < BANK_NAME_MAX ? length : BANK_NAME_MAX);
    name.len = (uint8_t)length;
    return name;
}

bank_wallet_txn bench_txn(unsigned number, int64_t created_utc, int64_t amount_cents) {
    static const char text[] = "Test payout";
    bank_wallet_txn txn;
    memset(&txn, 0, sizeof txn);
    wallet_bench_account(txn.txn_id, number);
    txn.txn_id[15] = 0x7a;
    txn.created_utc = created_utc;
    txn.amount_cents = amount_cents;
    txn.balance_after_cents = 50000 + amount_cents;
    txn.wallet = BENCH_WALLET_EUR;
    txn.subtype = 3;
    txn.type = 2;
    memcpy(txn.text, text, sizeof text - 1u);
    txn.text_len = (uint8_t)(sizeof text - 1u);
    return txn;
}

static unsigned stepped(uint16_t kind, const void *payload, uint32_t bytes) {
    return wallet_bench_send(kind, payload, bytes) == EVTEST_OK ? wallet_bench_outputs() : BENCH_STEP_FAILED;
}

unsigned bench_put_balance(const bank_wallet_balance *balance) {
    return stepped(BANK_WALLET_PUT_BALANCE, balance, sizeof *balance);
}

unsigned bench_put_beneficiary(const bank_wallet_beneficiary *beneficiary) {
    return stepped(BANK_WALLET_PUT_BENEFICIARY, beneficiary, sizeof *beneficiary);
}

unsigned bench_put_name_of(const bank_wallet_name *name) {
    return stepped(BANK_WALLET_PUT_BENEFICIARY_NAME, name, sizeof *name);
}

unsigned bench_put_name(unsigned number, uint8_t field, const char *text) {
    bank_wallet_name name = bench_name(number, field, text);
    return bench_put_name_of(&name);
}

unsigned bench_put_txn(const bank_wallet_txn *txn) {
    return stepped(BANK_WALLET_PUT_TXN, txn, sizeof *txn);
}

unsigned bench_pull(const unsigned *numbers, size_t count) {
    bank_wallet_beneficiary beneficiary;
    unsigned previous = 0;
    unsigned facts = 0;
    for (size_t index = 0; index < count; index++) {
        beneficiary = bench_beneficiary(numbers[index], previous, bench_iban(numbers[index]));
        facts += bench_put_beneficiary(&beneficiary);
        previous = numbers[index];
    }
    beneficiary = wallet_bench_end(previous);
    return facts + bench_put_beneficiary(&beneficiary);
}

bool bench_seed_balance(const bank_wallet_balance *balance) {
    return wallet_bench_fold_stored(BANK_WALLET_BALANCE_SET, balance, sizeof *balance);
}

bool bench_seed_beneficiary(const bank_wallet_beneficiary *beneficiary) {
    return wallet_bench_fold_stored(BANK_WALLET_BENEFICIARY_SET, beneficiary, sizeof *beneficiary);
}

bool bench_seed_name(const bank_wallet_name *name) {
    return wallet_bench_fold_stored(BANK_WALLET_BENEFICIARY_NAMED, name, sizeof *name);
}

bool bench_seed_txn(const bank_wallet_txn *txn) {
    return wallet_bench_fold_stored(BANK_WALLET_TXN_SET, txn, sizeof *txn);
}

const wallet_payee *bench_payee(unsigned number) {
    uint8_t account[BANK_ID_BYTES];
    wallet_bench_account(account, number);
    return wallet_payee_find(wallet_bench_book(), account);
}

bool wallet_bench_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || memcmp(text.ptr, expected, length) == 0);
}
