#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/calendar/cal/tests/cal_direct.h"
#include "systems/venue/calendar/cal/tests/cal_fuzz.h"
#include "systems/venue/calendar/cal/tests/cal_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, STORED_MAX = 12, INPUT_MAX = 2, PRELUDES = 8 };

static venue_calendar_state image;
static venue_calendar_calendar final_state;
static model_result expected;

static void require(bool holds) {
    if (!holds) abort();
}

static bool seed_brand_of_pool(void) {
    static const unsigned char name[] = {'I', 'n', 'v', 'e', 'n', 't', 'e', 'd'};
    static const unsigned char url[] = {'C', 'a', 'f', 0xC3, 0xA9, ' ', 0xE2, 0x82, 0xAC};
    calendar_brand_set head = {.brand = 1, .name_bytes = sizeof name, .url_bytes = sizeof url};
    unsigned char bytes[sizeof head + sizeof name + sizeof url];
    memcpy(bytes, &head, sizeof head);
    memcpy(bytes + sizeof head, name, sizeof name);
    memcpy(bytes + sizeof head + sizeof name, url, sizeof url);
    return cal_bench_fold_stored(CALENDAR_BRAND_SET, bytes, sizeof bytes);
}

static bool prepare(void) {
    calendar_put_event first = bench_core(1, 1000, 2000, 1);
    calendar_put_event second = bench_core(2, INT64_MIN, INT64_MAX, 1);
    return cal_bench_open() && seed_brand_of_pool() && bench_seed_event(&first) && bench_seed_event(&second) &&
           bench_seed_text(CALENDAR_EVENT_NAMED, 1, "Invented") && bench_seed_text(CALENDAR_EVENT_SLUGGED, 2, "Invented") &&
           bench_seed_series(1, "Invented");
}

static bool reset(void) {
    static bool opened;
    static uint32_t base_used;
    static uint64_t base_seq;
    evtest_kit *kit = cal_bench_kit();
    if (!opened || evtest_kit_spoiled(kit)) {
        if (!prepare()) return false;
        base_used = kit->journal_used;
        base_seq = kit->bench.next_seq;
        opened = true;
    }
    kit->journal_used = base_used;
    kit->bench.next_seq = base_seq;
    return evtest_kit_refold(kit) == EVTEST_OK;
}

static void fill_events(venue_calendar_calendar *place, uint32_t count) {
    for (unsigned number = 0; number < VENUE_CALENDAR_EVENTS_CAP; number++) {
        calendar_put_event core = bench_core(number + 100u, 1, 2, 1);
        memcpy(&place->events[number].core, &core, sizeof core);
        place->events[number].used = 1;
    }
    place->n_events = count;
}

static void fill_series(venue_calendar_calendar *place) {
    for (unsigned number = 1; number <= VENUE_CALENDAR_SERIES_CAP; number++) {
        bench_series_id(place->series[number - 1u].series_id, number + 100u);
    }
    place->n_series = VENUE_CALENDAR_SERIES_CAP;
}

static void prelude(uint8_t selector) {
    venue_calendar_calendar *place = &image.calendar;
    if (selector % PRELUDES == 0) return;
    memcpy(place, bench_calendar(), sizeof *place);
    if (selector % PRELUDES == 1) place->n_events = UINT32_MAX;
    if (selector % PRELUDES == 2) place->n_events = VENUE_CALENDAR_EVENTS_CAP;
    if (selector % PRELUDES == 3) fill_events(place, VENUE_CALENDAR_EVENTS_CAP);
    if (selector % PRELUDES == 4) place->n_series = UINT32_MAX;
    if (selector % PRELUDES == 5) fill_series(place);
    if (selector % PRELUDES == 6) place->brands[0].brand = 7;
    if (selector % PRELUDES == 7) fill_events(place, 0);
    require(cal_bench_preset(place));
}

static void fold_stored(const uint8_t *seed) {
    uint16_t kind = fuzz_kind_of(seed[0], false);
    fuzz_record record = fuzz_build(kind, seed);
    evtest_event event = {.kind = kind, .len = record.fixed_bytes + record.tail_bytes, .payload = cal_fuzz_payload,
                          .time_us = cal_fuzz_time(seed[5]), .stored = true};
    evtest_rc result = evtest_kit_fold(cal_bench_kit(), &event);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
}

typedef struct seen_fact {
    uint16_t kind;
    uint32_t length;
    const unsigned char *bytes;
} seen_fact;

static void require_fact(const model_fact *fact, const seen_fact *seen) {
    require(seen->kind == fact->kind && seen->length == fact->length);
    require(memcmp(seen->bytes, fact->bytes, seen->length) == 0);
}

static void check_kit(void) {
    require(bench_outputs() == expected.count);
    for (uint32_t index = 0; index < expected.count; index++) {
        seen_fact seen = {cal_bench_kind(index), cal_bench_length(index), cal_bench_payload(index)};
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

static void deliver_direct(const model_input *input) {
    direct_call call = {.kind = input->kind, .payload = input->fixed, .payload_bytes = input->fixed_bytes,
                        .tail = input->tail_bytes == 0 ? NULL : input->tail, .tail_bytes = input->tail_bytes,
                        .calendar = bench_calendar()};
    check_direct(cal_direct_run(&call));
}

static bool deliver(const uint8_t *seed) {
    uint16_t kind = fuzz_kind_of(seed[0], true);
    fuzz_record record = fuzz_build(kind, seed);
    model_input input = {.kind = kind, .fixed = cal_fuzz_payload, .fixed_bytes = record.fixed_bytes,
                         .tail = cal_fuzz_payload + record.fixed_bytes, .tail_bytes = record.tail_bytes};
    evtest_event event = {.kind = kind, .len = record.fixed_bytes + record.tail_bytes, .payload = cal_fuzz_payload,
                          .time_us = cal_fuzz_time(seed[5]), .stored = (seed[6] & 1u) != 0};
    evtest_rc result;
    model_decide(bench_calendar(), &input, &expected);
    if (seed[15] % 4u != 0u) {
        deliver_direct(&input);
        return false;
    }
    result = evtest_kit_step(cal_bench_kit(), &event);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) check_kit();
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / FUZZ_SEED_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (STORED_MAX + 1u);
    bool stepped = false;
    require(reset());
    if (size > 1) prelude(data[1]);
    if (count > stored + INPUT_MAX) count = stored + INPUT_MAX;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + HEADER_BYTES + index * FUZZ_SEED_BYTES;
        if (index < stored) fold_stored(seed);
        else stepped = deliver(seed) || stepped;
    }
    if (!stepped) return 0;
    memcpy(&final_state, bench_calendar(), sizeof final_state);
    require(evtest_kit_refold(cal_bench_kit()) == EVTEST_OK);
    require(memcmp(&final_state, bench_calendar(), sizeof final_state) == 0);
    return 0;
}
