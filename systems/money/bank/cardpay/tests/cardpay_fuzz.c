#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/bank/cardpay/tests/cardpay_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, STORED_MAX = 12, INPUT_MAX = 2, KIT_ONE_IN = 64, MATCH_SHIFT = 3, MATCH_ONE_IN = 4 };

static cardpay_match match_out;
static model_result expected;
static uint64_t runs_seen;
static uint64_t kit_steps;

static void require(bool holds) {
    if (!holds) abort();
}

static bool kit_reset(void) {
    static bool opened;
    static uint32_t base_used;
    static uint64_t base_seq;
    evtest_kit *kit = cardpay_bench_kit();
    if (!opened || evtest_kit_spoiled(kit)) {
        if (!cardpay_bench_open()) return false;
        base_used = kit->journal_used;
        base_seq = kit->bench.next_seq;
        opened = true;
    }
    kit->journal_used = base_used;
    kit->bench.next_seq = base_seq;
    return evtest_kit_refold(kit) == EVTEST_OK;
}

static void fold_stored(const uint8_t *seed) {
    fuzz_record record;
    cardpay_fuzz_stored(seed, &record);
    if (record.for_bank) require(direct_fold_bank(record.kind, record.bytes, record.length));
    else require(direct_fold_sales(record.kind, record.bytes, record.length));
}

static void require_output(uint16_t kind, uint32_t length, const unsigned char *bytes) {
    require(kind == expected.kind && length == expected.length);
    require(memcmp(bytes, expected.bytes, length) == 0);
}

static void deliver_direct(const fuzz_record *input) {
    const direct_sink *sink = cardpay_direct_run(input->kind, input->bytes, input->length, direct_bank());
    require(sink->reserves == expected.count && sink->commits == expected.count);
    if (expected.count == 1) require_output(sink->kinds[0], sink->lengths[0], sink->bytes[0]);
}

static void deliver_kit(const fuzz_record *input, bool stored) {
    evtest_event event = {.kind = input->kind, .len = input->length, .payload = input->bytes,
                          .time_us = (int64_t)BENCH_NOW * BENCH_MICROSECONDS, .stored = stored};
    evtest_rc result;
    kit_steps++;
    require(kit_reset() && cardpay_bench_preset(direct_bank()));
    result = evtest_kit_step(cardpay_bench_kit(), &event);
    require(result == EVTEST_OK);
    require(cardpay_bench_outputs() == expected.count);
    if (expected.count == 1) require_output(cardpay_bench_kind(0), expected.length, cardpay_bench_payload(0));
}

static void fold_expected(void) {
    if (expected.count == 1) require(direct_fold_bank(expected.kind, expected.bytes, expected.length));
}

static bool through_kit(const uint8_t *seed, const fuzz_record *input) {
    bool reserved = input->kind == BANK_CARDPAY_PUT_SALE && input->bytes[sizeof(bank_cardpay_sale) - 1u] != 0;
    return seed[12] % KIT_ONE_IN == 0 && !reserved && kit_steps * KIT_ONE_IN <= runs_seen;
}

static void deliver(const uint8_t *seed) {
    fuzz_record input;
    cardpay_fuzz_input(seed, &input);
    cardpay_model_decide(direct_bank(), &input, &expected);
    if (!through_kit(seed, &input)) {
        deliver_direct(&input);
        fold_expected();
        return;
    }
    deliver_kit(&input, (seed[13] & 1u) != 0);
    fold_expected();
    require(memcmp(cardpay_bench_bank(), direct_bank(), sizeof(money_bank_bank)) == 0);
}

static void check_night(int32_t night) {
    model_night asked = {.bank = direct_bank(), .sales = direct_sales(), .night = night};
    int64_t gap = -1;
    bool matched = cardpay_match_night(direct_bank(), direct_sales(), night, &match_out);
    bool raised = cardpay_gap(direct_bank(), direct_sales(), night, &gap);
    require(matched == (night >= BANK_DAY_MIN && night <= BANK_DAY_MAX));
    require(!matched || model_match_agrees(&asked, &match_out));
    require(model_gap_agrees(&asked, raised, gap));
}

static void match_at_the_end(const uint8_t *data, size_t size) {
    int32_t other;
    if (size < HEADER_BYTES || (data[1] >> MATCH_SHIFT) % MATCH_ONE_IN != 0) return;
    other = cardpay_fuzz_night(data[size - 1u]);
    check_night((data[size - 1u] & 1u) != 0 ? BENCH_NIGHT : other);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / FUZZ_SEED_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (STORED_MAX + 1u);
    runs_seen++;
    direct_reset();
    if (size >= HEADER_BYTES) cardpay_fuzz_prelude(direct_bank(), direct_sales(), data[1]);
    if (count > stored + INPUT_MAX) count = stored + INPUT_MAX;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + HEADER_BYTES + index * FUZZ_SEED_BYTES;
        if (index < stored) fold_stored(seed);
        else deliver(seed);
    }
    match_at_the_end(data, size);
    return 0;
}
