#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/tests/fixture.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_HEADER_BYTES = 3, FUZZ_PAYLOAD_CAP = 256 };

static evtest fuzz_bench;
static const uint16_t fuzz_kinds[] = {COUNTS_ADD,    COUNTS_ADDED, COUNTS_REFUSED, COUNTS_NOTE, COUNTS_POKE,
                                      FIXTURE_SIGNAL, EV_KIND_STARTED, EV_KIND_STEP_REFUSED, EV_NO_KIND,
                                      COUNTS_POKE + 1};
static const int64_t fuzz_times[] = {0, 1767225600123456, INT64_MIN, -1, INT64_MAX};

static void require(bool holds) {
    if (!holds) abort();
}

static evtest_event fuzz_event(const uint8_t *data, size_t size) {
    size_t payload_bytes = size - FUZZ_HEADER_BYTES;
    evtest_event event = {.kind = fuzz_kinds[data[0] % (sizeof fuzz_kinds / sizeof fuzz_kinds[0])],
                          .len = (uint32_t)(payload_bytes > FUZZ_PAYLOAD_CAP ? FUZZ_PAYLOAD_CAP : payload_bytes),
                          .payload = data + FUZZ_HEADER_BYTES,
                          .time_us = fuzz_times[data[1] % (sizeof fuzz_times / sizeof fuzz_times[0])],
                          .stored = (data[2] & 1u) != 0};
    return event;
}

static void check_outputs(const evtest *bench) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = evtest_output_count(bench);
    uint64_t seq = 0;
    for (uint32_t index = 0; index < count; index++) {
        const ev_entry *entry;
        require(evtest_output(bench, index, &head, &payload));
        entry = evplan_kind_of(&bench->plan, 0, head.kind)->entry;
        require(evcat_layout(entry, payload, head.len) == EVCAT_VALID);
        require(evcat_values(entry, payload, head.len) == EVCAT_VALID);
        require(head.seq > seq && head.cause != 0 && head.cause < head.seq);
        seq = head.seq;
    }
    require(!evtest_output(bench, count, &head, &payload) && payload == NULL);
    require(fixture_area_zero_from(bench, bench->output_bytes));
}

static void check_deliver(evtest_rc result, uint64_t before) {
    bool consumed = result == EVTEST_OK || result == EVTEST_REFUSED;
    require(result != EVTEST_ARG && result != EVTEST_MEMORY && result != EVTEST_WIRING && result != EVTEST_OUTPUT);
    require(consumed ? evtest_next_seq(&fuzz_bench) > before : evtest_next_seq(&fuzz_bench) == before);
    if (consumed) require((result == EVTEST_REFUSED) == (evtest_refusal(&fuzz_bench) != EV_REFUSED_NONE));
    if (result == EVTEST_OK) check_outputs(&fuzz_bench);
    if (result == EVTEST_REFUSED) require(evtest_output_count(&fuzz_bench) == 0);
}

static void check_fold(evtest_rc result, uint64_t before) {
    require(result == EVTEST_OK || result == EVTEST_UNKNOWN_KIND || result == EVTEST_INVALID);
    require(evtest_next_seq(&fuzz_bench) == before + (result == EVTEST_OK ? 1u : 0u));
}

static void run_case(const uint8_t *data, size_t size) {
    static const char *const modules[] = {"counts.counter", "counts.rogue"};
    evtest_event event = fuzz_event(data, size);
    uint64_t before;
    require(evtest_fixture_open(&fuzz_bench, modules[(data[2] >> 1) % 2u]));
    for (uint32_t round = 0; round < 3; round++) {
        before = evtest_next_seq(&fuzz_bench);
        if ((data[2] & 0x80u) != 0) check_fold(evtest_fold(&fuzz_bench, &event), before);
        else check_deliver(evtest_deliver(&fuzz_bench, &event), before);
        event.stored = !event.stored;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEADER_BYTES) return 0;
    run_case(data, size);
    return 0;
}
