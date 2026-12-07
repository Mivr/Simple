#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/shared/money_bank/tests/money_bank_fuzz_event.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 8, OP_MAX = 24, KIT_ONE_IN = 16, PRESET_CHOICES = 8 };

static model expected;
static model_fact fact;
static money_bank_bank image;
static money_bank_bank before;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t read_u32(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static bool presets(const uint8_t *data, size_t size) {
    return size >= HEADER_BYTES && data[0] % PRESET_CHOICES != 0;
}

static void prepare(const uint8_t *data, size_t size) {
    memset(&expected, 0, sizeof expected);
    if (!presets(data, size)) {
        memset(&image, 0, sizeof image);
        return;
    }
    money_bank_model_preset(&expected, data[0], read_u32(data + 2));
    model_export(&expected, &image);
}

static void apply_direct(const uint8_t *record) {
    fuzz_event_build(record, expected.n_requests, &fact);
    require(money_bank_bench_direct_fold_at(fact.kind, fact.bytes, fact.length, fact.time_us));
    money_bank_model_apply(&expected, &fact);
}

static void apply_kit(const uint8_t *record) {
    evtest_rc result;
    fuzz_event_build(record, expected.n_requests, &fact);
    result = evtest_kit_fold(money_bank_bench_kit(), &(evtest_event){.kind = fact.kind, .len = fact.length,
                             .payload = fact.bytes, .time_us = fact.time_us, .stored = true});
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) money_bank_model_apply(&expected, &fact);
}

static size_t operations(size_t size) {
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / FUZZ_OP_BYTES;
    return count > OP_MAX ? OP_MAX : count;
}

static void run_direct(const uint8_t *data, size_t size) {
    money_bank_bench_direct_reset();
    *money_bank_bench_direct() = image;
    for (size_t index = 0; index < operations(size); index++) apply_direct(data + HEADER_BYTES + index * FUZZ_OP_BYTES);
    model_compare(&expected, money_bank_bench_direct());
}

static void run_kit(const uint8_t *data, size_t size) {
    require(money_bank_bench_open());
    require(evtest_kit_preset(money_bank_bench_kit(), "money.bank", &image, sizeof image) == EVTEST_OK);
    for (size_t index = 0; index < operations(size) && index < 8u; index++) {
        apply_kit(data + HEADER_BYTES + index * FUZZ_OP_BYTES);
    }
    model_compare(&expected, money_bank_bench_bank());
    if (presets(data, size)) return;
    before = *money_bank_bench_bank();
    require(evtest_kit_refold(money_bank_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, money_bank_bench_bank(), sizeof before) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    prepare(data, size);
    if (size >= HEADER_BYTES && data[1] % KIT_ONE_IN == 0) run_kit(data, size);
    else run_direct(data, size);
    return 0;
}
