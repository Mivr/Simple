#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/shared/outside_venue/tests/outside_venue_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 4, RECORD_BYTES = 8, STORED_MAX = 12, SELECT_BYTES = 8, JUNK_UNIT = 28 };

static fuzz_model model;
static outside_venue_venue image;
static _Alignas(8) unsigned char payload[BENCH_PAYLOAD_BYTES];

static void apply_model(const fuzz_record *record) {
    if (record->kind <= OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED) {
        model_calendar_apply(&model.calendar, record->kind, payload, record->length);
    } else {
        model_book_apply(&model.book, record->kind, payload, record->length);
    }
}

static void apply_record(const uint8_t *record, bool direct) {
    fuzz_record built;
    int64_t time_us = record[0] % 3u == 0u ? fuzz_extreme(record[1]) : BENCH_NOW * 1000000;
    memset(payload, 0, sizeof payload);
    built = outside_venue_fuzz_build(record, direct, payload);
    model_set_time(time_us);
    if (direct) {
        outside_venue_bench_fold_direct_at(built.kind, payload, built.length, time_us);
        apply_model(&built);
    } else {
        evtest_rc result = outside_venue_bench_fold_at(built.kind, payload, built.length, time_us);
        outside_venue_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
        if (result == EVTEST_OK) apply_model(&built);
    }
    fuzz_check_state(&model);
}

static void fill_calendar(outside_venue_calendar *calendar, unsigned count) {
    for (unsigned number = 0; number < count; number++) {
        outside_venue_event *entry = &calendar->events[number];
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

static void fill_series(outside_venue_calendar *calendar, unsigned count, bool counted) {
    for (unsigned number = 1; number <= count; number++) {
        outside_venue_bench_series_id(calendar->series[number * 7u].series_id, number);
        calendar->series[number * 7u].name[0] = (char)('a' + number % 3u);
    }
    calendar->n_series = counted ? count : 0u;
}

static void fill_records(model_book *book, unsigned count) {
    for (unsigned slot = 0; slot < count; slot++) {
        book->records[slot].flags = OUTSIDE_VENUE_RECORD_USED;
        if (slot < 5) outside_venue_bench_resv_id(book->records[slot].core.reservation, slot);
        else book->records[slot].core.reservation[0] = 0xC1;
        book->records[slot].core.reservation[14] = (uint8_t)(slot >> 8);
        book->records[slot].core.reservation[15] = (uint8_t)slot;
    }
    book->n_records = count;
}

static void fill_entries(model_book *book, unsigned count, uint8_t state) {
    for (unsigned slot = 0; slot < count; slot++) {
        outside_venue_entry *entry = &book->entries[slot];
        entry->state = (uint8_t)(1u + (state + slot) % 3u);
        entry->request.change = slot < 6 ? (uint32_t)slot + 1u : 1000u + slot;
        entry->request.kind = (uint8_t)(1u + (state + slot) % 4u);
        entry->request.fields = (uint8_t)(state + slot);
        entry->request.texts = (uint8_t)((state + slot) % 32u);
        outside_venue_bench_resv_id(entry->request.resv, (slot + state) % 5u);
    }
}

static void seat_counters(model_book *book, const uint8_t *data) {
    book->n_dropped = UINT32_MAX - data[2] % 3u;
    book->n_refused = UINT32_MAX - data[3] % 3u;
    book->n_blobs = (data[1] & 32u) != 0 ? 0u : UINT32_MAX;
    book->last_change = UINT32_MAX - data[1] % 3u;
    model.calendar.n_rejected = UINT32_MAX - data[2] % 3u;
    if ((data[1] & 128u) != 0) model.calendar.n_events = UINT32_MAX - data[2] % 3u;
    if ((data[1] & 4u) != 0) model.calendar.n_events = OUTSIDE_VENUE_EVENTS_CAP - data[3] % 2u;
    if ((data[1] & 64u) != 0) model.calendar.n_series = UINT32_MAX;
    if ((data[1] & 16u) != 0) book->n_records = (data[1] & 8u) != 0 ? 0u : UINT32_MAX;
}

static void seat_pool(model_book *book, const uint8_t *data) {
    uint32_t units = OUTSIDE_VENUE_POOL_BYTES / JUNK_UNIT;
    if (data[3] % 4u == 0u) book->used = OUTSIDE_VENUE_POOL_BYTES + 1u + data[2];
    else if (data[3] % 4u == 1u) book->used = (units - data[2] % 3u) * JUNK_UNIT;
    else if (data[3] % 4u == 3u) book->walk_broken = 1;
    if (data[3] % 4u == 2u) book->used = (uint32_t)(data[2] % 8u) * JUNK_UNIT;
    if (book->walk_broken != 0) book->used = JUNK_UNIT + data[2] % 16u;
}

static void copy_model_to_image(void) {
    memset(&image, 0, sizeof image);
    image.calendar = model.calendar;
    memcpy(image.reservations.records, model.book.records, sizeof model.book.records);
    memcpy(image.reservations.entries, model.book.entries, sizeof model.book.entries);
    image.reservations.n_records = model.book.n_records;
    image.reservations.last_change = model.book.last_change;
    image.reservations.n_dropped = model.book.n_dropped;
    image.reservations.n_refused = model.book.n_refused;
    image.reservations.used = model.book.used;
    image.reservations.n_blobs = model.book.n_blobs;
    if (model.book.walk_broken == 0) return;
    image.reservations.pool[0] = 1;
    image.reservations.pool[16] = 2;
    image.reservations.pool[25] = 0xFF;
}

static void seat_state(const uint8_t *data) {
    memset(&model, 0, sizeof model);
    if ((data[0] & 2u) != 0) fill_calendar(&model.calendar, data[2] * 2u % (OUTSIDE_VENUE_EVENTS_CAP + 1u));
    if ((data[0] & 2u) != 0) fill_series(&model.calendar, data[3] % 6u, (data[1] & 2u) == 0);
    if ((data[0] & 4u) != 0) fill_records(&model.book, data[3] % 2u == 0u ? OUTSIDE_VENUE_RECORDS_CAP : data[3] % 7u);
    if ((data[0] & 64u) != 0) fill_entries(&model.book, data[2] % 2u == 0u ? OUTSIDE_VENUE_ENTRIES_CAP : data[2] % 9u, data[3]);
    if ((data[0] & 16u) != 0) seat_counters(&model.book, data);
    if ((data[0] & 32u) != 0) seat_pool(&model.book, data);
    if ((data[0] & 118u) == 0) return;
    copy_model_to_image();
    outside_venue_fuzz_require(outside_venue_bench_preset_state(&image) == EVTEST_OK);
}

static size_t start_case(const uint8_t *data, size_t size) {
    size_t count = data[1] % (STORED_MAX + 1u);
    if (count > (size - HEADER_BYTES) / RECORD_BYTES) count = (size - HEADER_BYTES) / RECORD_BYTES;
    outside_venue_fuzz_require(outside_venue_bench_reset());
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
    outside_venue_fuzz_check_reads(&model, tail + RECORD_BYTES);
    if ((data[0] & 8u) == 0 && (data[0] & 118u) == 0) {
        outside_venue_fuzz_require(evtest_kit_refold(outside_venue_bench_kit()) == EVTEST_OK);
        fuzz_check_state(&model);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    run_case(data, size);
    return 0;
}
