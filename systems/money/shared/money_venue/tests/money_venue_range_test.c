#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

enum { FAR_EVENT = 1000 };

static money_venue_venue before;
static unsigned char payload[512];

static bool fill_all(void) {
    money_venue_line line[1] = {{BENCH_HOST, 1, 0, 0}};
    char name[16];
    if (!money_venue_bench_open() || money_venue_bench_fill_people(PEOPLE_CAP) != EVTEST_OK) return false;
    if (!money_venue_bench_fill_events(MONEY_VENUE_EVENTS_CAP)) return false;
    for (unsigned number = 1; number <= MONEY_VENUE_POSITIONS_CAP; number++) {
        (void)snprintf(name, sizeof name, "position %u", number);
        if (!money_venue_bench_position((uint8_t)number, name, 100)) return false;
    }
    for (unsigned series = 1; series <= MONEY_VENUE_SERIES_CAP; series++) {
        if (!money_venue_bench_defaults(series, line, 1)) return false;
    }
    for (unsigned index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        if (!money_venue_bench_row(FAR_EVENT + index, (money_venue_bench_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0)) return false;
    }
    return true;
}

static void fold_raw(uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    money_venue_bench_fold_direct(kind, payload, fixed_bytes);
}

static void fold_calendar_past_the_array(void) {
    calendar_event_set core = money_venue_bench_core(FAR_EVENT + 5000, 1, 2, 1);
    (void)money_venue_bench_event_set(&core);
    (void)money_venue_bench_text(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, FAR_EVENT + 5000, "x");
    (void)money_venue_bench_link(FAR_EVENT + 5000, 2);
    (void)money_venue_bench_remove_event(FAR_EVENT + 5000);
}

static void fold_people_past_the_array(void) {
    (void)money_venue_bench_added(PEOPLE_CAP + 1u, "Late Example", "late@example.com");
    (void)money_venue_bench_named(PEOPLE_CAP + 1u, "Late Example");
    (void)money_venue_bench_email_set(UINT32_MAX, "late@example.com");
    (void)money_venue_bench_removed(0);
}

static void fold_roster_past_the_array(void) {
    staff_position position = {.position = 33};
    staff_defaults defaults = {.line_count = MONEY_VENUE_LINES_CAP + 1};
    staff_shift_row row = money_venue_bench_row_fact(FAR_EVENT + 5000, (money_venue_bench_place){BENCH_DOOR, 1}, 0, 0);
    staff_frozen frozen = {.start_utc = 1, .end_utc = 2};
    staff_defaults extra = {.line_count = 1};
    money_venue_bench_id(frozen.event, FAR_EVENT + 5000);
    fold_raw(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &position, sizeof position);
    position.position = UINT8_MAX;
    fold_raw(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &position, sizeof position);
    fold_raw(MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, &defaults, sizeof defaults);
    money_venue_bench_series_id(extra.series, MONEY_VENUE_SERIES_CAP + 5);
    fold_raw(MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, &extra, sizeof extra);
    fold_raw(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row);
    fold_raw(MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &frozen, sizeof frozen);
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, fill_all());
    before = *money_venue_bench_state();
    fold_calendar_past_the_array();
    fold_people_past_the_array();
    fold_roster_past_the_array();
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_rejected, 3);
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_rejected, 4);
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_unapplied, 6);
    before.calendar.n_rejected += 3;
    before.people.n_rejected += 4;
    before.roster.n_unapplied += 6;
    CHECK_EQ_MEM(test, money_venue_bench_state(), sizeof before, &before, sizeof before);
}

static void t_a_stored_defaults_set_with_a_short_tail_is_unapplied(ctest_t *test) {
    staff_defaults defaults = {.line_count = 3};
    money_venue_line lines[3] = {{1, 1, 0, 0}, {2, 1, 0, 0}, {3, 1, 0, 0}};
    CHECK(test, money_venue_bench_open());
    money_venue_bench_series_id(defaults.series, 4);
    memcpy(payload, &defaults, sizeof defaults);
    memcpy(payload + sizeof defaults, lines, sizeof lines);
    money_venue_bench_fold_direct(MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, payload, sizeof defaults + 2 * sizeof lines[0]);
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_unapplied, 1);
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_series, 0);
    money_venue_bench_fold_direct(MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, payload, sizeof defaults + sizeof lines);
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_series, 1);
}

static void t_a_stored_defaults_set_with_heads_past_the_limit_is_unapplied(ctest_t *test) {
    money_venue_line many[2] = {{1, 255, 0, 0}, {2, 255, 0, 0}};
    money_venue_line none[2] = {{1, 0, 0, 0}, {2, 0, 0, 0}};
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_defaults(4, many, 2));
    CHECK(test, money_venue_bench_defaults(4, none, 2));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_unapplied, 2);
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_series, 0);
}

static void fold_text_direct(uint16_t kind, unsigned number, const char *text, uint32_t bytes) {
    calendar_put_name head = {.text_bytes = (uint16_t)bytes};
    money_venue_bench_id(head.event_id, number);
    memcpy(payload, &head, sizeof head);
    memcpy(payload + sizeof head, text, bytes);
    money_venue_bench_fold_direct(kind, payload, (uint32_t)sizeof head + bytes);
}

static void t_an_event_text_of_57_bytes_is_counted_not_stored(ctest_t *test) {
    char text[MONEY_VENUE_TEXT + 1];
    memset(text, 'x', sizeof text);
    CHECK(test, money_venue_bench_open());
    fold_text_direct(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, 3, text, MONEY_VENUE_TEXT + 1u);
    fold_text_direct(MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, 3, text, MONEY_VENUE_TEXT + 1u);
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_rejected, 2);
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, 0);
    fold_text_direct(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, 3, text, MONEY_VENUE_TEXT);
    CHECK_EQ_U64(test, money_venue_bench_entry(3)->name[MONEY_VENUE_TEXT - 1], 'x');
}

static void t_a_freed_slot_is_claimed_first(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_fill_events(4));
    CHECK(test, money_venue_bench_remove_event(1));
    CHECK(test, money_venue_bench_event(9, 100, 200));
    CHECK(test, money_venue_event_at(money_venue_bench_state(), 1) == money_venue_bench_entry(9));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, 4);
}

static void t_event_at_skips_unused_slots_and_stops_at_the_array(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_event(1, 100, 200));
    CHECK(test, money_venue_event_at(money_venue_bench_state(), 0) != NULL);
    CHECK(test, money_venue_event_at(money_venue_bench_state(), 1) == NULL);
    CHECK(test, money_venue_event_at(money_venue_bench_state(), MONEY_VENUE_EVENTS_CAP) == NULL);
    CHECK(test, money_venue_event_at(NULL, 0) == NULL);
}

CTEST_SUITE("money_venue_range",
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"a_stored_defaults_set_with_a_short_tail_is_unapplied", t_a_stored_defaults_set_with_a_short_tail_is_unapplied},
    {"a_stored_defaults_set_with_heads_past_the_limit_is_unapplied",
     t_a_stored_defaults_set_with_heads_past_the_limit_is_unapplied},
    {"an_event_text_of_57_bytes_is_counted_not_stored", t_an_event_text_of_57_bytes_is_counted_not_stored},
    {"a_freed_slot_is_claimed_first", t_a_freed_slot_is_claimed_first},
    {"event_at_skips_unused_slots_and_stops_at_the_array", t_event_at_skips_unused_slots_and_stops_at_the_array})
