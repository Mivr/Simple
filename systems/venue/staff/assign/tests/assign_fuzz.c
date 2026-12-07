#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/assign/tests/assign_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, STEP_MAX = 4, SETUP_BYTES = 16 };

static shifts_roster before;
static shifts_roster refolded;
static direct_sink sink;

static void fold_stored(const uint8_t *seed) {
    fuzz_record record = assign_fuzz_fold_record(seed);
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = fuzz_payload,
                          .time_us = seed[9] % 2u == 0u ? assign_bench_seconds(BENCH_NOW) : (int64_t)assign_fuzz_u64(seed + 8),
                          .stored = true};
    evtest_rc result = evtest_kit_fold(assign_bench_kit(), &event);
    assign_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
}

static void step_through_the_kit(const fuzz_record *record, int64_t time_us, bool stored) {
    evtest_event event = {.kind = record->kind, .len = record->len, .payload = fuzz_payload, .time_us = time_us,
                          .stored = stored};
    evtest_rc result;
    memcpy(&before, assign_bench_roster(), sizeof before);
    result = evtest_kit_step(assign_bench_kit(), &event);
    assign_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result != EVTEST_OK) return;
    assign_fuzz_outputs_of_kit();
    fuzz_check(&before, record, true);
}

static void step_directly(const fuzz_record *record) {
    direct_call call = {.kind = record->kind, .payload = fuzz_payload, .payload_bytes = record->fixed_bytes,
                        .tail = fuzz_payload + record->fixed_bytes, .tail_bytes = record->len - record->fixed_bytes,
                        .world = {assign_bench_roster(), bench_reader().calendar, bench_people()}};
    memcpy(&before, assign_bench_roster(), sizeof before);
    direct_run(&call, &sink);
    assign_fuzz_outputs_of_sink(&sink);
    fuzz_check(&before, record, false);
}

static void step(const uint8_t *seed) {
    fuzz_record record = fuzz_request_record(seed);
    if (seed[12] % 4u == 3u) step_through_the_kit(&record, assign_bench_seconds(BENCH_NOW), seed[0] >= 128);
    else step_directly(&record);
}

static void run(const uint8_t *data, size_t count, size_t stored) {
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + SETUP_BYTES + index * FUZZ_OP_BYTES;
        if (index < stored) fold_stored(seed);
        else step(seed);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count;
    size_t stored;
    if (size < SETUP_BYTES) return 0;
    count = (size - SETUP_BYTES) / FUZZ_OP_BYTES;
    stored = data[0] % (STORED_MAX + 1u);
    fuzz_setup(data);
    if (count > stored + STEP_MAX) count = stored + STEP_MAX;
    run(data, count, stored);
    memcpy(&refolded, assign_bench_roster(), sizeof refolded);
    assign_fuzz_require(evtest_kit_refold(assign_bench_kit()) == EVTEST_OK);
    assign_fuzz_require(memcmp(&refolded, assign_bench_roster(), sizeof refolded) == 0);
    return 0;
}
