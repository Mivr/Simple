#include <stdlib.h>
#include <string.h>

#include "systems/outside/shared/outside_venue/tests/outside_venue_fuzz.h"

static const outside_venue_event *events[OUTSIDE_VENUE_EVENTS_CAP];
static const outside_venue_series *listed[OUTSIDE_VENUE_SERIES_CAP];

void outside_venue_fuzz_require(bool holds) {
    if (!holds) abort();
}

void fuzz_check_state(const fuzz_model *model) {
    const outside_venue_venue *state = outside_venue_bench_state();
    const outside_venue_reservations *book = &state->reservations;
    outside_venue_fuzz_require(memcmp(&state->calendar, &model->calendar, sizeof model->calendar) == 0);
    outside_venue_fuzz_require(memcmp(book->records, model->book.records, sizeof book->records) == 0);
    outside_venue_fuzz_require(memcmp(book->entries, model->book.entries, sizeof book->entries) == 0);
    outside_venue_fuzz_require(book->n_records == model->book.n_records && book->last_change == model->book.last_change);
    outside_venue_fuzz_require(book->n_dropped == model->book.n_dropped && book->n_refused == model->book.n_refused);
    outside_venue_fuzz_require(book->used == model->book.used && book->n_blobs == model->book.n_blobs);
}

static void check_events(const fuzz_model *model, const uint8_t *bytes) {
    outside_venue_span span = {.from_utc = fuzz_extreme(bytes[0]), .to_utc = fuzz_extreme(bytes[1])};
    size_t cap = (bytes[2] & 128u) != 0 ? OUTSIDE_VENUE_EVENTS_CAP : 1u + bytes[2] % 8u;
    size_t expected = outside_venue_model_between(&model->calendar, span.from_utc, span.to_utc);
    size_t count = outside_venue_events_between(outside_venue_bench_state(), &span, events, cap);
    outside_venue_fuzz_require(count == (expected < cap ? expected : cap));
    for (size_t index = 1; index < count; index++) outside_venue_fuzz_require(events[index - 1]->core.start_utc <= events[index]->core.start_utc);
}

static void check_series(const fuzz_model *model, const uint8_t *bytes) {
    size_t cap = 1u + bytes[3] % OUTSIDE_VENUE_SERIES_CAP;
    size_t expected = outside_venue_model_series_count(&model->calendar);
    size_t count = outside_venue_series_list(outside_venue_bench_state(), listed, cap);
    outside_venue_fuzz_require(count == (expected < cap ? expected : cap));
    for (size_t index = 1; index < count; index++) {
        outside_venue_fuzz_require(memcmp(listed[index - 1]->name, listed[index]->name, OUTSIDE_VENUE_TEXT) <= 0);
    }
}

static void require_same(const outside_venue_outbound *real, const model_outbound *expected) {
    outside_venue_fuzz_require(real->request.change == expected->change);
    for (unsigned field = 0; field < OUTSIDE_VENUE_TEXT_FIELDS; field++) {
        outside_venue_fuzz_require(real->text[field].len == expected->lengths[field]);
        if (expected->lengths[field] == 0) continue;
        outside_venue_fuzz_require(memcmp(real->text[field].ptr, expected->texts[field], expected->lengths[field]) == 0);
    }
}

static void check_outbound(const fuzz_model *model, const uint8_t *bytes) {
    static const uint32_t changes[8] = {0, 1, 2, 3, 4, 5, 0x7FFFFFFF, UINT32_MAX};
    outside_venue_outbound real;
    model_outbound expected;
    bool found = outside_venue_next_outbound(outside_venue_bench_state(), &real);
    outside_venue_fuzz_require(found == model_next_outbound(&model->book, &expected));
    if (found) require_same(&real, &expected);
    for (unsigned index = 0; index < 3; index++) {
        uint32_t change = changes[(bytes[4] + index * 3u) % 8u];
        found = outside_venue_outbound_of(outside_venue_bench_state(), change, &real);
        outside_venue_fuzz_require(found == model_outbound_of(&model->book, change, &expected));
        if (found) require_same(&real, &expected);
    }
}

static bool held_by_model(const model_book *book, const uint8_t *identity) {
    for (unsigned slot = 0; slot < OUTSIDE_VENUE_RECORDS_CAP; slot++) {
        if ((book->records[slot].flags & 1u) != 0 && memcmp(book->records[slot].core.reservation, identity, 16) == 0) return true;
    }
    return false;
}

static void check_counts(const fuzz_model *model) {
    outside_venue_tally real;
    outside_venue_tally expected;
    uint8_t ids[4][16];
    size_t count;
    outside_venue_counts(outside_venue_bench_state(), &real);
    model_counts(&model->book, &expected);
    outside_venue_fuzz_require(memcmp(&real, &expected, sizeof real) == 0);
    count = outside_venue_record_ids(outside_venue_bench_state(), NULL, ids, 4);
    outside_venue_fuzz_require(count <= 4);
    for (size_t index = 0; index < count; index++) {
        outside_venue_fuzz_require(held_by_model(&model->book, ids[index]));
        outside_venue_fuzz_require(index == 0 || memcmp(ids[index - 1], ids[index], 16) < 0);
    }
}

void outside_venue_fuzz_check_reads(const fuzz_model *model, const uint8_t *bytes) {
    check_events(model, bytes);
    check_series(model, bytes);
    check_outbound(model, bytes);
    check_counts(model);
}
