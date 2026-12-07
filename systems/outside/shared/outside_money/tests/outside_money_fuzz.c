#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/shared/outside_money/tests/outside_money_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 4, STORED_MAX = 12, SELECT_BYTES = 4, KIT_SHARE = 16 };

static outside_money_money model;
static outside_money_money direct_state;
static _Alignas(8) unsigned char payload[FUZZ_PAYLOAD_BYTES];

static bool through_kit(const uint8_t *data, size_t size) {
    uint32_t hash = 2166136261u;
    for (size_t index = 0; index < size; index++) hash = (hash ^ data[index]) * 16777619u;
    return hash % KIT_SHARE == 0u;
}

static void apply_direct(const uint8_t *record) {
    fuzz_record built = outside_money_fuzz_build(record, payload);
    outside_money_bench_fold_direct(&direct_state, built.kind, payload);
    outside_money_model_apply(&model, built.kind, payload);
    outside_money_fuzz_require(memcmp(&direct_state, &model, sizeof model) == 0);
}

static void apply_kit(const uint8_t *record) {
    fuzz_record built = outside_money_fuzz_build(record, payload);
    evtest_rc result = outside_money_bench_fold(built.kind, payload, built.length);
    outside_money_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) outside_money_model_apply(&model, built.kind, payload);
    outside_money_fuzz_require(memcmp(outside_money_bench_state(), &model, sizeof model) == 0);
}

static size_t record_count(const uint8_t *data, size_t size) {
    size_t count = data[1] % (STORED_MAX + 2u);
    size_t room = (size - HEADER_BYTES) / FUZZ_RECORD_BYTES;
    return count < room ? count : room;
}

static void run_kit(const uint8_t *data, size_t count, const uint8_t *select) {
    bool seated = (data[0] & 30u) != 0;
    outside_money_fuzz_require(outside_money_bench_reset());
    fuzz_seat(&model, data);
    if (seated) outside_money_fuzz_require(outside_money_bench_preset(&model) == EVTEST_OK);
    for (size_t index = 0; index < count; index++) apply_kit(data + HEADER_BYTES + index * FUZZ_RECORD_BYTES);
    outside_money_fuzz_check_reads(outside_money_bench_state(), &model, select);
    if (seated) return;
    outside_money_fuzz_require(evtest_kit_refold(outside_money_bench_kit()) == EVTEST_OK);
    outside_money_fuzz_require(memcmp(outside_money_bench_state(), &model, sizeof model) == 0);
}

static void run_direct(const uint8_t *data, size_t count, const uint8_t *select) {
    fuzz_seat(&model, data);
    direct_state = model;
    for (size_t index = 0; index < count; index++) apply_direct(data + HEADER_BYTES + index * FUZZ_RECORD_BYTES);
    outside_money_fuzz_check_reads(&direct_state, &model, select);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t select[SELECT_BYTES] = {0};
    if (size < HEADER_BYTES) return 0;
    size_t count = record_count(data, size);
    size_t used = HEADER_BYTES + count * FUZZ_RECORD_BYTES;
    memcpy(select, data + used, size - used < SELECT_BYTES ? size - used : SELECT_BYTES);
    if (through_kit(data, size)) run_kit(data, count, select);
    else run_direct(data, count, select);
    return 0;
}
