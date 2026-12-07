#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_bench.h"

enum { EVENTS_SEEN = 8 };

typedef struct answer_seen {
    reservations_answered fixed;
    const unsigned char *text;
    uint32_t text_bytes;
} answer_seen;

static const char winter_list[] = "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"include_cancelled\":true,"
                                  "\"offset\":1}";
static const char first_reservation[] = "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"}";
static const char late_book[] = "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"table\":\"booth-4\","
                                "\"party_size\":9,\"arrival\":\"23:15\",\"guest_name\":\"Cleo Invented\"}";

static bool answer_of(uint16_t tool, const char *arguments, answer_seen *seen) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    if (ask_bench_ask(tool, arguments) != EVTEST_OK || ask_bench_outputs() != 1u) return false;
    if (ask_bench_output_kind(0) != RESERVATIONS_ANSWERED || !ask_bench_output_payload(0, &payload, &bytes)) return false;
    if (bytes < RESERVATIONS_ANSWERED_BYTES) return false;
    memcpy(&seen->fixed, payload, sizeof seen->fixed);
    seen->text = payload + RESERVATIONS_ANSWERED_BYTES;
    seen->text_bytes = bytes - RESERVATIONS_ANSWERED_BYTES;
    return seen->fixed.text_bytes == seen->text_bytes;
}

static const resv_book *held_book(void) {
    uint32_t held = 0;
    const void *found = evtest_state(&ask_bench_kit()->bench, "reservations.book", &held);
    return held == sizeof(resv_book) ? found : NULL;
}

static const venue_calendar_calendar *held_calendar(void) {
    uint32_t held = 0;
    const void *found = evtest_state(&ask_bench_kit()->bench, "venue.calendar", &held);
    return held == sizeof(venue_calendar_calendar) ? found : NULL;
}

static bool held(const uint8_t reservation[RESERVATIONS_ID_BYTES]) {
    resv_view_row row;
    return held_book() != NULL && resv_view(held_book(), reservation, &row);
}

static uint64_t listed(const uint8_t event[RESERVATIONS_ID_BYTES], bool with_cancelled) {
    resv_filter filter = {.with_cancelled = with_cancelled};
    memcpy(filter.event, event, sizeof filter.event);
    return resv_list_event(held_book(), &filter, NULL, 0);
}

static bool unused_fields_clear(const reservations_answered *fixed) {
    static const char no_table[RESERVATIONS_TABLE_BYTES];
    return fixed->field == 0u && fixed->change == 0u && memcmp(fixed->table, no_table, sizeof no_table) == 0;
}

static void t_a_list_by_event_names_what_the_view_lists(ctest_t *test) {
    answer_seen seen;
    uint8_t winter[RESERVATIONS_ID_BYTES];
    ask_bench_event_id(winter, ASK_BENCH_WINTER);
    CHECK(test, ask_bench_seeded());
    CHECK(test, answer_of(RESERVATIONS_TOOL_LIST, winter_list, &seen));
    CHECK_EQ_U64(test, seen.fixed.outcome, RESERVATIONS_OUTCOME_READ);
    CHECK_EQ_U64(test, seen.fixed.target, RESERVATIONS_TARGET_EVENT);
    CHECK(test, memcmp(seen.fixed.event, winter, sizeof winter) == 0);
    CHECK_EQ_U64(test, seen.fixed.include_cancelled, 1);
    CHECK_EQ_U64(test, seen.fixed.offset, 1);
    CHECK(test, seen.fixed.offset + 1u <= listed(seen.fixed.event, true));
    CHECK_EQ_U64(test, seen.text_bytes, 0);
    CHECK(test, unused_fields_clear(&seen.fixed));
}

static void t_a_list_by_date_names_a_night_the_view_finds(ctest_t *test) {
    answer_seen seen;
    const venue_calendar_entry *events[EVENTS_SEEN];
    uint8_t winter[RESERVATIONS_ID_BYTES];
    ask_bench_event_id(winter, ASK_BENCH_WINTER);
    CHECK(test, ask_bench_seeded());
    CHECK(test, answer_of(RESERVATIONS_TOOL_LIST, "{\"date\":\"2026-12-05\"}", &seen));
    CHECK_EQ_U64(test, seen.fixed.outcome, RESERVATIONS_OUTCOME_READ);
    CHECK_EQ_U64(test, seen.fixed.target, RESERVATIONS_TARGET_NIGHT);
    CHECK_EQ_U64(test, seen.fixed.include_cancelled, 0);
    CHECK_EQ_U64(test, seen.fixed.offset, 0);
    CHECK_EQ_U64(test, venue_calendar_events_on_night(held_calendar(), seen.fixed.night, events, EVENTS_SEEN), 2);
    CHECK(test, memcmp(events[0]->core.event_id, winter, sizeof winter) == 0);
    CHECK_EQ_U64(test, venue_calendar_event_night(events[0]), seen.fixed.night);
    CHECK(test, unused_fields_clear(&seen.fixed));
}

static void t_a_get_names_a_reservation_the_view_shows(ctest_t *test) {
    answer_seen seen;
    uint8_t first[RESERVATIONS_ID_BYTES];
    ask_bench_resv_id(first, 1);
    CHECK(test, ask_bench_seeded());
    CHECK(test, answer_of(RESERVATIONS_TOOL_GET, first_reservation, &seen));
    CHECK_EQ_U64(test, seen.fixed.outcome, RESERVATIONS_OUTCOME_READ);
    CHECK(test, memcmp(seen.fixed.reservation, first, sizeof first) == 0);
    CHECK(test, held(seen.fixed.reservation));
    CHECK_EQ_U64(test, seen.text_bytes, 0);
    CHECK(test, unused_fields_clear(&seen.fixed));
}

static void t_an_update_refusal_names_a_held_reservation(ctest_t *test) {
    answer_seen seen;
    CHECK(test, ask_bench_seeded());
    CHECK(test, answer_of(RESERVATIONS_TOOL_UPDATE,
                          "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\",\"arrival\":\"24:00\"}", &seen));
    CHECK_EQ_U64(test, seen.fixed.outcome, RESERVATIONS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, seen.fixed.reason, RESERVATIONS_REJECT_BAD_ARRIVAL);
    CHECK(test, held(seen.fixed.reservation));
    CHECK_EQ_U64(test, seen.text_bytes, 0);
    CHECK(test, unused_fields_clear(&seen.fixed));
}

static void t_a_book_refusal_carries_its_reason_only(ctest_t *test) {
    answer_seen seen;
    static const uint8_t none[RESERVATIONS_ID_BYTES];
    CHECK(test, ask_bench_seeded());
    CHECK(test, answer_of(RESERVATIONS_TOOL_BOOK, late_book, &seen));
    CHECK_EQ_U64(test, seen.fixed.outcome, RESERVATIONS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, seen.fixed.reason, RESERVATIONS_REJECT_BAD_PARTY);
    CHECK(test, memcmp(seen.fixed.reservation, none, sizeof none) == 0);
    CHECK_EQ_U64(test, seen.text_bytes, 0);
    CHECK(test, unused_fields_clear(&seen.fixed));
}

static bool error_text_is_one_line(uint16_t tool, const char *arguments) {
    answer_seen seen;
    if (!answer_of(tool, arguments, &seen) || seen.fixed.outcome != RESERVATIONS_OUTCOME_BAD_ARGUMENTS) return false;
    if (seen.text_bytes == 0u || seen.fixed.reason != 0u || !unused_fields_clear(&seen.fixed)) return false;
    return memchr(seen.text, '\n', seen.text_bytes) == NULL;
}

static void t_an_argument_error_ends_without_a_newline(ctest_t *test) {
    CHECK(test, ask_bench_seeded());
    CHECK(test, error_text_is_one_line(RESERVATIONS_TOOL_LIST, "{\"zz\":1}"));
    CHECK(test, error_text_is_one_line(RESERVATIONS_TOOL_LIST, "{\"date\":\"2026-12-05\",\"offset\":2}"));
    CHECK(test, error_text_is_one_line(RESERVATIONS_TOOL_GET, "{}"));
    CHECK(test, error_text_is_one_line(RESERVATIONS_TOOL_UPDATE, first_reservation));
    CHECK(test, error_text_is_one_line(RESERVATIONS_TOOL_CANCEL, first_reservation));
    CHECK(test, error_text_is_one_line(RESERVATIONS_TOOL_REINSTATE, "{\"reservation_id\":\"x\"}"));
    CHECK(test, error_text_is_one_line(RESERVATIONS_TOOL_BOOK, "{\"date\":\"2026-12-05\"}"));
}

static void t_a_broken_call_is_a_refusal_without_a_reason(ctest_t *test) {
    answer_seen seen;
    CHECK(test, ask_bench_standard());
    for (uint16_t tool = 0; tool < RESERVATIONS_TOOL_COUNT; tool++) {
        CHECK(test, answer_of(tool, "[]", &seen));
        CHECK_EQ_U64(test, seen.fixed.outcome, RESERVATIONS_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, seen.fixed.reason, 0);
        CHECK(test, unused_fields_clear(&seen.fixed));
    }
}

CTEST_SUITE("reservations_ask_view",
            {"a_list_by_event_names_what_the_view_lists", t_a_list_by_event_names_what_the_view_lists},
            {"a_list_by_date_names_a_night_the_view_finds", t_a_list_by_date_names_a_night_the_view_finds},
            {"a_get_names_a_reservation_the_view_shows", t_a_get_names_a_reservation_the_view_shows},
            {"an_update_refusal_names_a_held_reservation", t_an_update_refusal_names_a_held_reservation},
            {"a_book_refusal_carries_its_reason_only", t_a_book_refusal_carries_its_reason_only},
            {"an_argument_error_ends_without_a_newline", t_an_argument_error_ends_without_a_newline},
            {"a_broken_call_is_a_refusal_without_a_reason", t_a_broken_call_is_a_refusal_without_a_reason})
