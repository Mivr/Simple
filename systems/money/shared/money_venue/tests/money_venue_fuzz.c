#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_venue/tests/money_venue_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 4, RECORD_BYTES = 8, STORED_MAX = 12, PAYLOAD_BYTES = 256, SELECT_BYTES = 8 };

static money_venue_venue model;
static money_venue_venue image;
static _Alignas(8) unsigned char payload[PAYLOAD_BYTES];

static void apply_model(const fuzz_record *record) {
    if (record->kind >= MONEY_FOREIGN_CALENDAR_EVENT_SET && record->kind <= MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET) {
        money_venue_model_calendar_apply(&model.calendar, record->kind, payload, record->length);
    } else if (record->kind >= MONEY_FOREIGN_PEOPLE_ADDED && record->kind <= MONEY_FOREIGN_PEOPLE_REMOVED) {
        model_people_apply(&model.people, record->kind, payload, record->length);
    } else {
        model_roster_apply(&model.roster, record->kind, payload, record->length);
    }
}

static void require_state_equals_model(void) {
    const money_venue_venue *state = money_venue_bench_state();
    money_venue_fuzz_require(memcmp(&state->calendar, &model.calendar, sizeof model.calendar) == 0);
    money_venue_fuzz_require(memcmp(&state->people, &model.people, sizeof model.people) == 0);
    money_venue_fuzz_require(memcmp(&state->roster, &model.roster, sizeof model.roster) == 0);
}

static void apply_record(const uint8_t *record, bool direct) {
    fuzz_record built;
    int64_t time_us = record[0] % 3u == 0u ? money_venue_fuzz_extreme(record[1]) : BENCH_NOW * 1000000;
    memset(payload, 0, sizeof payload);
    built = money_venue_fuzz_build(record, direct, payload);
    money_venue_model_set_time(time_us);
    if (direct) {
        money_venue_bench_fold_direct_at(built.kind, payload, built.length, time_us);
        apply_model(&built);
    } else {
        evtest_rc result = money_venue_bench_fold_at(built.kind, payload, built.length, time_us);
        money_venue_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
        if (result == EVTEST_OK) apply_model(&built);
    }
    require_state_equals_model();
}

static void fill_calendar(money_venue_calendar *calendar, unsigned count) {
    for (unsigned number = 0; number < count; number++) {
        money_venue_event *entry = &calendar->events[number];
        entry->used = 1;
        entry->core.event_id[0] = 0xC0;
        entry->core.event_id[15] = (uint8_t)number;
        entry->core.event_id[14] = (uint8_t)(number >> 8);
        entry->core.start_utc = (int64_t)number * 3600;
        entry->core.end_utc = entry->core.start_utc + 7200;
        entry->core.brand = (uint8_t)(1 + number % 8u);
    }
    calendar->n_events = count;
}

static void fill_rows(money_venue_held *entry, unsigned count) {
    for (unsigned index = 0; index < count; index++) {
        entry->row[index] = (money_venue_row){.position = (uint8_t)(1 + index / 4u), .slot = (uint8_t)(1 + index % 4u), .flags = 1};
    }
    entry->n_rows = (uint8_t)count;
}

static void fill_roster(money_venue_roster *roster, unsigned count, unsigned rows) {
    for (unsigned number = 0; number < count; number++) {
        money_venue_held *entry = &roster->event[number];
        entry->state = MONEY_VENUE_ENTRY_OPEN;
        if (number < 6) money_venue_bench_id(entry->identity, number);
        else entry->identity[0] = 0xC1;
        entry->identity[15] = (uint8_t)number;
        entry->identity[14] = (uint8_t)(number >> 8);
        fill_rows(entry, number < 6 ? rows : 1u);
    }
    roster->n_events = count;
}

static void seat_state(const uint8_t *data) {
    memset(&model, 0, sizeof model);
    if ((data[0] & 2u) != 0) fill_calendar(&model.calendar, data[2] * 2u % (MONEY_VENUE_EVENTS_CAP + 1u));
    if ((data[0] & 4u) != 0) fill_roster(&model.roster, data[3] * 3u % (MONEY_VENUE_ROSTER_EVENTS_CAP + 1u), 14u + data[2] % 3u);
    if ((data[0] & 16u) != 0) {
        model.calendar.n_rejected = UINT32_MAX - data[2] % 3u;
        model.people.n_rejected = UINT32_MAX - data[3] % 3u;
        model.roster.n_unapplied = UINT32_MAX - data[1] % 3u;
        if ((data[1] & 128u) != 0) model.calendar.n_events = UINT32_MAX - data[2] % 3u;
        if ((data[1] & 16u) != 0) model.roster.n_events = (data[1] & 32u) != 0 ? 0u : UINT32_MAX - data[1] % 3u;
    }
    if ((data[0] & 32u) != 0) model.people.n_people = (data[1] & 64u) != 0 ? UINT32_MAX : data[1] % 130u;
    if ((data[0] & 54u) == 0) return;
    image = model;
    money_venue_fuzz_require(money_venue_bench_preset_state(&image) == EVTEST_OK);
}

static size_t start_case(const uint8_t *data, size_t size) {
    size_t count = data[1] % (STORED_MAX + 1u);
    if (count > (size - HEADER_BYTES) / RECORD_BYTES) count = (size - HEADER_BYTES) / RECORD_BYTES;
    money_venue_fuzz_require(money_venue_bench_reset());
    seat_state(data);
    for (size_t index = 0; index < count; index++) apply_record(data + HEADER_BYTES + index * RECORD_BYTES, false);
    return HEADER_BYTES + count * RECORD_BYTES;
}

static void run_case(const uint8_t *data, size_t size) {
    uint8_t tail[RECORD_BYTES + SELECT_BYTES] = {0};
    size_t offset = start_case(data, size);
    size_t rest = size - offset < sizeof tail ? size - offset : sizeof tail;
    memcpy(tail, data + offset, rest);
    apply_record(tail, (data[0] & 8u) != 0);
    money_venue_fuzz_check_reads(&model, tail + RECORD_BYTES);
    if ((data[0] & 8u) == 0 && (data[0] & 54u) == 0) {
        money_venue_fuzz_require(evtest_kit_refold(money_venue_bench_kit()) == EVTEST_OK);
        require_state_equals_model();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    run_case(data, size);
    return 0;
}
