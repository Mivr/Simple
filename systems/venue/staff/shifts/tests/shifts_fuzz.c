#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/shifts/tests/shifts_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, STEP_MAX = 4, SETUP_BYTES = 16 };

static shifts_roster before;
static shifts_roster refolded;

static void fold_stored(const uint8_t *seed) {
    fuzz_record record = fuzz_fold_record(seed);
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = fuzz_payload,
                          .time_us = fuzz_time(seed[9], fuzz_u64(seed + 8)), .stored = true};
    evtest_rc result = evtest_kit_fold(bench_kit(), &event);
    fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
}

static void step(const uint8_t *seed) {
    fuzz_record record = fuzz_step_record(seed);
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = fuzz_payload,
                          .time_us = fuzz_time(seed[9], fuzz_u64(seed + 8)), .stored = seed[0] >= 128};
    evtest_rc result;
    memcpy(&before, bench_roster(), sizeof before);
    result = evtest_kit_step(bench_kit(), &event);
    fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result != EVTEST_OK) return;
    if (record.kind == STAFF_CLOCK_TICK) fuzz_check_tick(&before, event.time_us);
    else fuzz_check_request(&before, record.kind, fuzz_payload);
}

static void run(const uint8_t *data, size_t count, size_t stored) {
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + SETUP_BYTES + index * FUZZ_OP_BYTES;
        if (index < stored) fold_stored(seed);
        else step(seed);
        fuzz_check_roster(bench_roster());
        if (index + 1u == count || index % 4u == 3u) fuzz_check_reads(bench_roster(), seed);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count;
    size_t stored;
    if (size < SETUP_BYTES) return 0;
    count = (size - SETUP_BYTES) / FUZZ_OP_BYTES;
    stored = data[0] % (STORED_MAX + 1u);
    fuzz_require(bench_open());
    fuzz_setup_calendar(data);
    if (count > stored + STEP_MAX) count = stored + STEP_MAX;
    run(data, count, stored);
    memcpy(&refolded, bench_roster(), sizeof refolded);
    fuzz_require(evtest_kit_refold(bench_kit()) == EVTEST_OK);
    fuzz_require(memcmp(&refolded, bench_roster(), sizeof refolded) == 0);
    return 0;
}
