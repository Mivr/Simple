#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/bank/wallet/tests/wallet_direct.h"
#include "systems/money/bank/wallet/tests/wallet_fuzz.h"
#include "systems/money/bank/wallet/tests/wallet_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, STORED_MAX = 12, INPUT_MAX = 3 };

static wallet_state image;
static wallet_book expected_book;
static wallet_book final_book;
static model_result expected;

typedef struct seen_fact {
    uint16_t kind;
    uint32_t length;
    const unsigned char *bytes;
} seen_fact;

static void require(bool holds) {
    if (!holds) abort();
}

static bool seed_known_state(void) {
    bank_wallet_balance balance = bench_balance(100, 5, BENCH_EUR, 1);
    bank_wallet_beneficiary first = bench_beneficiary(1, 0, bench_iban(0));
    bank_wallet_beneficiary second = bench_beneficiary(2, 0, bench_iban(1));
    bank_wallet_name name = bench_name(1, BANK_NAME_BENEFICIARY, "Example Ice Ltd");
    bank_wallet_txn txn = bench_txn(1, BENCH_TIME, 7);
    return wallet_bench_open() && bench_seed_balance(&balance) && bench_seed_beneficiary(&first) &&
           bench_seed_beneficiary(&second) && bench_seed_name(&name) && bench_seed_txn(&txn);
}

static bool reset(void) {
    static bool opened;
    static uint32_t base_used;
    static uint64_t base_seq;
    evtest_kit *kit = wallet_bench_kit();
    if (!opened || evtest_kit_spoiled(kit)) {
        if (!seed_known_state()) return false;
        base_used = kit->journal_used;
        base_seq = kit->bench.next_seq;
        opened = true;
    }
    kit->journal_used = base_used;
    kit->bench.next_seq = base_seq;
    if (evtest_kit_refold(kit) != EVTEST_OK) return false;
    memcpy(&expected_book, wallet_bench_book(), sizeof expected_book);
    return true;
}

static void prelude(uint8_t selector) {
    if (selector % FUZZ_PRELUDES == 0) return;
    wallet_fuzz_prelude(&image.book, wallet_bench_book(), selector);
    memcpy(wallet_bench_image(), &image.book, sizeof image.book);
    require(wallet_bench_preset());
    memcpy(&expected_book, wallet_bench_book(), sizeof expected_book);
}

static void fold_stored(const uint8_t *seed) {
    uint16_t kind = wallet_fuzz_kind_of(seed[0], false);
    uint32_t length = wallet_fuzz_build(kind, seed);
    evtest_event event = {.kind = kind, .len = length, .payload = wallet_fuzz_payload, .time_us = wallet_fuzz_time(seed[5]),
                          .stored = true};
    evtest_rc result = evtest_kit_fold(wallet_bench_kit(), &event);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) wallet_model_fold(&expected_book, kind, wallet_fuzz_payload);
}

static void require_fact(const model_fact *fact, const seen_fact *seen) {
    require(seen->kind == fact->kind && seen->length == fact->length);
    require(memcmp(seen->bytes, fact->bytes, seen->length) == 0);
}

static void fold_expected(void) {
    for (uint32_t index = 0; index < expected.count; index++) {
        wallet_model_fold(&expected_book, expected.facts[index].kind, expected.facts[index].bytes);
    }
}

static void check_kit(void) {
    require(wallet_bench_outputs() == expected.count);
    for (uint32_t index = 0; index < expected.count; index++) {
        seen_fact seen = {wallet_bench_kind(index), wallet_bench_length(index), wallet_bench_payload(index)};
        require_fact(&expected.facts[index], &seen);
    }
}

static void check_direct(const direct_sink *sink) {
    require(sink->reserves == expected.count && sink->commits == expected.count);
    for (uint32_t index = 0; index < expected.count; index++) {
        seen_fact seen = {sink->kinds[index], sink->lengths[index], sink->bytes[index]};
        require_fact(&expected.facts[index], &seen);
    }
}

static bool deliver(const uint8_t *seed) {
    uint16_t kind = wallet_fuzz_kind_of(seed[0], true);
    uint32_t length = wallet_fuzz_build(kind, seed);
    evtest_event event = {.kind = kind, .len = length, .payload = wallet_fuzz_payload, .time_us = wallet_fuzz_time(seed[5]),
                          .stored = (seed[6] & 1u) != 0};
    direct_call call = {.kind = kind, .payload = wallet_fuzz_payload, .payload_bytes = length, .book = wallet_bench_book()};
    evtest_rc result;
    wallet_model_decide(wallet_bench_book(), kind, wallet_fuzz_payload, &expected);
    if (seed[15] % 4u != 0u) {
        check_direct(wallet_direct_run(&call));
        return false;
    }
    result = evtest_kit_step(wallet_bench_kit(), &event);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result != EVTEST_OK) return false;
    check_kit();
    fold_expected();
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / FUZZ_SEED_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (STORED_MAX + 1u);
    require(reset());
    if (size > 1) prelude(data[1]);
    if (count > stored + INPUT_MAX) count = stored + INPUT_MAX;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + HEADER_BYTES + index * FUZZ_SEED_BYTES;
        if (index < stored) fold_stored(seed);
        else (void)deliver(seed);
    }
    require(memcmp(&expected_book, wallet_bench_book(), sizeof expected_book) == 0);
    memcpy(&final_book, wallet_bench_book(), sizeof final_book);
    require(evtest_kit_refold(wallet_bench_kit()) == EVTEST_OK);
    require(memcmp(&final_book, wallet_bench_book(), sizeof final_book) == 0);
    return 0;
}
