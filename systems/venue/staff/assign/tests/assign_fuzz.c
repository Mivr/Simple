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
    fuzz_record record = fuzz_fold_record(seed);
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = fuzz_payload,
                          .time_us = seed[9] % 2u == 0u ? bench_seconds(BENCH_NOW) : (int64_t)fuzz_u64(seed + 8),
                          .stored = true};
    evtest_rc result = evtest_kit_fold(bench_kit(), &event);
    fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
}

static void step_through_the_kit(const fuzz_record *record, int64_t time_us, bool stored) {
    evtest_event event = {.kind = record->kind, .len = record->len, .payload = fuzz_payload, .time_us = time_us,
                          .stored = stored};
    evtest_rc result;
    memcpy(&before, bench_roster(), sizeof before);
    result = evtest_kit_step(bench_kit(), &event);
    fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result != EVTEST_OK) return;
    fuzz_outputs_of_kit();
    fuzz_check(&before, record, true);
}

static void step_directly(const fuzz_record *record) {
    direct_call call = {.kind = record->kind, .payload = fuzz_payload, .payload_bytes = record->fixed_bytes,
                        .tail = fuzz_payload + record->fixed_bytes, .tail_bytes = record->len - record->fixed_bytes,
                        .world = {bench_roster(), bench_reader().calendar, bench_people()}};
    memcpy(&before, bench_roster(), sizeof before);
    direct_run(&call, &sink);
    fuzz_outputs_of_sink(&sink);
    fuzz_check(&before, record, false);
}

static void step(const uint8_t *seed) {
    fuzz_record record = fuzz_request_record(seed);
    if (seed[12] % 4u == 3u) step_through_the_kit(&record, bench_seconds(BENCH_NOW), seed[0] >= 128);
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
    memcpy(&refolded, bench_roster(), sizeof refolded);
    fuzz_require(evtest_kit_refold(bench_kit()) == EVTEST_OK);
    fuzz_require(memcmp(&refolded, bench_roster(), sizeof refolded) == 0);
    return 0;
}
