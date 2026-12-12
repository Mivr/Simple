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
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = shifts_fuzz_payload,
                          .time_us = fuzz_time(seed[9], fuzz_u64(seed + 8)), .stored = true};
    evtest_rc result;
    if (record.kind == STAFF_SHIFTS_DEFAULTS_SET && seed[10] % 2u == 0u) event.time_us = shifts_bench_seconds(BENCH_NOW);
    result = evtest_kit_fold(shifts_bench_kit(), &event);
    fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
}

static void step_through_the_kit(const fuzz_record *record, evtest_event *event) {
    evtest_rc result;
    memcpy(&before, bench_roster(), sizeof before);
    result = shifts_bench_step(event);
    fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result != EVTEST_OK) return;
    before.wake_s = bench_roster()->wake_s;
    fuzz_outputs_of_kit();
    if (record->kind == STAFF_CLOCK_TICK) fuzz_check_tick(&before, event->time_us);
    else fuzz_check_request(&before, record->kind, shifts_fuzz_payload);
}

static void step_directly(const fuzz_record *record, int64_t time_us) {
    static direct_sink sink;
    direct_call call = {.kind = record->kind, .payload = shifts_fuzz_payload, .payload_bytes = record->len,
                        .tail = shifts_fuzz_payload + sizeof(staff_put_defaults), .tail_bytes = 0,
                        .roster = bench_roster(), .calendar = shifts_bench_calendar(), .time_us = time_us};
    if (record->kind == STAFF_SHIFTS_PUT_DEFAULTS) call.tail_bytes = record->len - (uint32_t)sizeof(staff_put_defaults);
    shifts_direct_run(&call, &sink);
    fuzz_outputs_of_sink(&sink);
    if (record->kind == STAFF_CLOCK_TICK) fuzz_check_tick(bench_roster(), time_us);
    else fuzz_check_request(bench_roster(), record->kind, shifts_fuzz_payload);
}

static void start_through_the_kit(int64_t time_us) {
    evtest_rc result = shifts_bench_start_at(time_us);
    fuzz_require(result == EVTEST_OK || evtest_kit_spoiled(shifts_bench_kit()));
}

static bool step(const uint8_t *seed) {
    fuzz_record record = fuzz_step_record(seed);
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = shifts_fuzz_payload,
                          .time_us = fuzz_time(seed[9], fuzz_u64(seed + 8)), .stored = seed[0] >= 128};
    if (record.kind == STAFF_CLOCK_TICK && seed[10] % 2u == 0u) event.time_us = shifts_bench_seconds(BENCH_NOW);
    if (seed[0] % 16u == 15u) {
        start_through_the_kit(event.time_us);
        return true;
    }
    if (seed[0] % 4u == 3u) step_through_the_kit(&record, &event);
    else step_directly(&record, event.time_us);
    return seed[0] % 4u == 3u;
}

static void run(const uint8_t *data, size_t count, size_t stored) {
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + SETUP_BYTES + index * FUZZ_OP_BYTES;
        bool changed = true;
        if (index < stored) fold_stored(seed);
        else changed = step(seed);
        if (changed) fuzz_check_roster(bench_roster());
        if (index + 1u == count || index % 4u == 3u) fuzz_check_reads(bench_roster(), seed);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count;
    size_t stored;
    if (size < SETUP_BYTES) return 0;
    count = (size - SETUP_BYTES) / FUZZ_OP_BYTES;
    stored = data[0] % (STORED_MAX + 1u);
    fuzz_require(shifts_bench_reset());
    fuzz_setup_calendar(data);
    if (count > stored + STEP_MAX) count = stored + STEP_MAX;
    run(data, count, stored);
    memcpy(&refolded, bench_roster(), sizeof refolded);
    fuzz_require(evtest_kit_refold(shifts_bench_kit()) == EVTEST_OK);
    fuzz_require(memcmp(&refolded, bench_roster(), sizeof refolded) == 0);
    return 0;
}
