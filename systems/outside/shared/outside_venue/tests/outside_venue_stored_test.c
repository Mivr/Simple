#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static outside_venue_venue image;
static outside_venue_venue kept;
static unsigned char payload[BENCH_PAYLOAD_BYTES];
static const outside_venue_event *found[4];

static const outside_venue_reservations *book(void) {
    return &outside_venue_bench_state()->reservations;
}

static bool preset(void) {
    return outside_venue_bench_preset_state(&image) == EVTEST_OK;
}

static void fold_direct(uint16_t kind, const void *bytes, uint32_t length) {
    outside_venue_bench_fold_direct_at(kind, bytes, length, BENCH_NOW * 1000000);
}

static uint32_t notes_request(uint32_t change, uint16_t notes_bytes) {
    reservations_requested request = outside_venue_bench_request(1, change, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_NOTES);
    request.texts = RESERVATIONS_TEXT_BIT_NOTES;
    request.notes_bytes = notes_bytes;
    memcpy(payload, &request, sizeof request);
    memset(payload + sizeof request, 'n', notes_bytes);
    return (uint32_t)sizeof request + notes_bytes;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    memset(&image, 0, sizeof image);
    image.calendar.n_events = UINT32_MAX;
    image.calendar.n_series = UINT32_MAX;
    image.calendar.n_rejected = UINT32_MAX;
    image.reservations.n_records = UINT32_MAX;
    image.reservations.n_dropped = UINT32_MAX;
    image.reservations.n_refused = UINT32_MAX;
    image.reservations.n_blobs = UINT32_MAX;
    CHECK(test, preset());
    CHECK(test, outside_venue_bench_event(1, 100, 200) && outside_venue_bench_series(1, "One"));
    CHECK(test, outside_venue_bench_seed(1, "booth-1"));
    CHECK_EQ_U64(test, outside_venue_bench_state()->calendar.n_events, UINT32_MAX);
    CHECK_EQ_U64(test, outside_venue_bench_state()->calendar.n_rejected, UINT32_MAX);
    CHECK_EQ_U64(test, outside_venue_bench_state()->calendar.n_series, UINT32_MAX);
    CHECK(test, outside_venue_bench_entry(1) == NULL);
    CHECK_EQ_U64(test, book()->n_records, UINT32_MAX);
    CHECK(test, outside_venue_bench_mirror(1) != NULL);
}

static void t_a_stored_event_count_at_the_cap_refuses_a_new_event(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    memset(&image, 0, sizeof image);
    image.calendar.n_events = OUTSIDE_VENUE_EVENTS_CAP;
    CHECK(test, preset());
    CHECK(test, outside_venue_bench_event(1, 100, 200));
    CHECK_EQ_U64(test, outside_venue_bench_state()->calendar.n_rejected, 1);
    CHECK(test, outside_venue_bench_entry(1) == NULL);
    image.calendar.n_events = OUTSIDE_VENUE_EVENTS_CAP - 1u;
    CHECK(test, preset());
    CHECK(test, outside_venue_bench_event(1, 100, 200));
    CHECK(test, outside_venue_bench_entry(1) != NULL);
    CHECK_EQ_U64(test, outside_venue_bench_state()->calendar.n_events, OUTSIDE_VENUE_EVENTS_CAP);
}

static void t_counts_stored_at_zero_never_wrap(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    memset(&image, 0, sizeof image);
    image.calendar.events[3].used = 1;
    outside_venue_bench_id(image.calendar.events[3].core.event_id, 3);
    outside_venue_bench_series_id(image.calendar.series[2].series_id, 2);
    image.reservations.records[5].flags = OUTSIDE_VENUE_RECORD_USED;
    outside_venue_bench_resv_id(image.reservations.records[5].core.reservation, 5);
    CHECK(test, preset());
    CHECK(test, outside_venue_bench_remove_event(3) && outside_venue_bench_drop_series(2) && outside_venue_bench_removed(5));
    CHECK_EQ_U64(test, outside_venue_bench_state()->calendar.n_events, 0);
    CHECK_EQ_U64(test, outside_venue_bench_state()->calendar.n_series, 0);
    CHECK_EQ_U64(test, book()->n_records, 0);
    CHECK(test, outside_venue_bench_mirror(5) == NULL);
}

static void seat_one_blob_of_change_one(void) {
    memset(&image, 0, sizeof image);
    image.reservations.entries[0].state = OUTSIDE_VENUE_ENTRY_WAITING;
    image.reservations.entries[0].request.change = 1;
    image.reservations.entries[0].request.texts = RESERVATIONS_TEXT_BIT_NOTES;
    image.reservations.pool[0] = 1;
    image.reservations.pool[16] = 2;
    image.reservations.pool[24] = 5;
    memcpy(image.reservations.pool + OUTSIDE_VENUE_BLOB_HEADER, "notes", 5);
}

static void t_a_blob_within_the_pool_use_is_read(ctest_t *test) {
    outside_venue_outbound out;
    CHECK(test, outside_venue_bench_open());
    seat_one_blob_of_change_one();
    image.reservations.used = OUTSIDE_VENUE_BLOB_HEADER + 5u;
    CHECK(test, preset());
    CHECK(test, outside_venue_next_outbound(outside_venue_bench_state(), &out));
    CHECK(test, outside_venue_bench_is(out.text[RESERVATIONS_FIELD_NOTES - 1], "notes"));
}

static void t_pool_use_stored_past_the_pool_refuses_every_text(ctest_t *test) {
    outside_venue_outbound out;
    CHECK(test, outside_venue_bench_open());
    seat_one_blob_of_change_one();
    image.reservations.used = OUTSIDE_VENUE_POOL_BYTES + 1u;
    CHECK(test, preset());
    CHECK(test, !outside_venue_next_outbound(outside_venue_bench_state(), &out));
    fold_direct(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, payload, notes_request(2, 11));
    CHECK_EQ_U64(test, book()->n_refused, 1);
    CHECK_EQ_U64(test, book()->used, OUTSIDE_VENUE_POOL_BYTES + 1u);
    CHECK(test, !outside_venue_next_outbound(outside_venue_bench_state(), &out));
    fold_direct(OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, &(reservations_forgotten){.change = 2}, 8);
    CHECK_EQ_U64(test, book()->used, OUTSIDE_VENUE_POOL_BYTES + 1u);
}

static void t_a_stored_blob_longer_than_the_pool_use_hides_the_texts(ctest_t *test) {
    outside_venue_outbound out;
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_reset());
    fold_direct(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, payload, notes_request(1, 11));
    image = *outside_venue_bench_state();
    image.reservations.pool[18 + 2 * 3 + 1] = 0xFF;
    CHECK(test, preset());
    CHECK(test, !outside_venue_next_outbound(outside_venue_bench_state(), &out));
    fold_direct(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, payload, notes_request(1, 12));
    CHECK_EQ_U64(test, book()->used, OUTSIDE_VENUE_BLOB_HEADER * 2u + 11u + 12u);
    CHECK(test, !outside_venue_next_outbound(outside_venue_bench_state(), &out));
}

static void t_a_text_that_does_not_fit_the_pool_is_refused(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    memset(&image, 0, sizeof image);
    image.reservations.used = OUTSIDE_VENUE_POOL_BYTES - OUTSIDE_VENUE_BLOB_HEADER - 10u;
    CHECK(test, preset());
    fold_direct(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, payload, notes_request(1, 11));
    CHECK_EQ_U64(test, book()->n_refused, 1);
    CHECK_EQ_U64(test, book()->used, OUTSIDE_VENUE_POOL_BYTES - OUTSIDE_VENUE_BLOB_HEADER - 10u);
    fold_direct(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, payload, notes_request(2, 10));
    CHECK_EQ_U64(test, book()->n_refused, 1);
    CHECK_EQ_U64(test, book()->used, OUTSIDE_VENUE_POOL_BYTES);
}

static void t_a_text_past_its_limit_or_a_short_tail_is_refused(ctest_t *test) {
    uint32_t length = notes_request(1, RESERVATIONS_NOTES_MAX + 1u);
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_reset());
    fold_direct(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, payload, length);
    CHECK_EQ_U64(test, book()->n_refused, 1);
    CHECK_EQ_U64(test, book()->used, 0);
    length = notes_request(2, 30);
    fold_direct(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, payload, length - 1u);
    CHECK_EQ_U64(test, book()->n_refused, 2);
    CHECK(test, outside_venue_entry_of(outside_venue_bench_state(), 2) != NULL);
    CHECK_EQ_U64(test, book()->used, 0);
}

static void t_lengths_summing_past_sixteen_bits_are_refused(ctest_t *test) {
    reservations_requested request = outside_venue_bench_request(1, 1, RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL);
    request.texts = RESERVATIONS_TEXTS_ALL;
    request.name_bytes = request.phone_bytes = request.email_bytes = request.notes_bytes = request.reason_bytes = 65535;
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_reset());
    fold_direct(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, &request, sizeof request);
    CHECK_EQ_U64(test, book()->n_refused, 1);
    CHECK_EQ_U64(test, book()->used, 0);
}

static void t_extreme_stored_times_give_a_night_and_never_overflow(ctest_t *test) {
    calendar_event_set early = outside_venue_bench_core(1, INT64_MIN, INT64_MAX, 1);
    calendar_event_set late = outside_venue_bench_core(2, INT64_MAX, INT64_MIN, 1);
    outside_venue_span span = {.from_utc = INT64_MIN, .to_utc = INT64_MAX};
    reservations_requested request = outside_venue_bench_request(1, 1, RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS);
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_event_set(&early) && outside_venue_bench_event_set(&late));
    CHECK_EQ_U64(test, outside_venue_events_between(outside_venue_bench_state(), &span, found, 4), 2);
    outside_venue_bench_fold_direct_at(OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, &request, sizeof request, INT64_MAX);
    CHECK_EQ_I64(test, outside_venue_entry_of(outside_venue_bench_state(), 1)->request.at_utc, INT64_MAX / 1000000);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    outside_venue_bench_sample sample;
    CHECK(test, outside_venue_bench_open());
    for (unsigned index = 0; index < BENCH_SAMPLE_COUNT; index++) {
        outside_venue_bench_sample_of(index, &sample);
        CHECK_EQ_I64(test, outside_venue_bench_fold(sample.kind, sample.bytes, sample.length, true), EVTEST_OK);
    }
    kept = *outside_venue_bench_state();
    CHECK_EQ_I64(test, evtest_kit_refold(outside_venue_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, outside_venue_bench_state(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("outside_venue_stored",
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"a_stored_event_count_at_the_cap_refuses_a_new_event", t_a_stored_event_count_at_the_cap_refuses_a_new_event},
    {"counts_stored_at_zero_never_wrap", t_counts_stored_at_zero_never_wrap},
    {"a_blob_within_the_pool_use_is_read", t_a_blob_within_the_pool_use_is_read},
    {"pool_use_stored_past_the_pool_refuses_every_text", t_pool_use_stored_past_the_pool_refuses_every_text},
    {"a_stored_blob_longer_than_the_pool_use_hides_the_texts", t_a_stored_blob_longer_than_the_pool_use_hides_the_texts},
    {"a_text_that_does_not_fit_the_pool_is_refused", t_a_text_that_does_not_fit_the_pool_is_refused},
    {"a_text_past_its_limit_or_a_short_tail_is_refused", t_a_text_past_its_limit_or_a_short_tail_is_refused},
    {"lengths_summing_past_sixteen_bits_are_refused", t_lengths_summing_past_sixteen_bits_are_refused},
    {"extreme_stored_times_give_a_night_and_never_overflow", t_extreme_stored_times_give_a_night_and_never_overflow},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state})
