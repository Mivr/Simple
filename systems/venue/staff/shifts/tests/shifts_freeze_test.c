#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"
#include "systems/venue/staff/shifts/tests/shifts_direct.h"

enum { NIGHT_HOURS = 5 };

static shifts_roster before;
static shifts_roster preset;
static shifts_shift shown[SHIFTS_PER_EVENT];
static direct_sink sink;

static bool world(void) {
    shifts_line lines[2] = {{BENCH_BARMAN, 2, -60, 60}, {BENCH_HOST, 1, -30, 0}};
    return shifts_bench_open() && bench_positions() && bench_series(3) && bench_defaults(3, lines, 2, BENCH_NOW - 100 * BENCH_DAY);
}

static bool night(unsigned event, int64_t start, bool with_series) {
    if (!bench_event(event, start, start + NIGHT_HOURS * BENCH_HOUR)) return false;
    return !with_series || bench_link(event, 3);
}

static uint32_t tick_count(int64_t seconds) {
    if (bench_commit_calendar() && shifts_bench_tick(seconds) != EVTEST_OK) return 0xFFFF;
    return shifts_bench_count();
}

static void t_a_tick_freezes_only_started_events_of_the_last_31_days(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(10, BENCH_NOW - 31 * BENCH_DAY - 1, true));
    CHECK(test, night(11, BENCH_NOW - 5 * BENCH_DAY, true));
    CHECK(test, night(12, BENCH_NOW + 2, true));
    CHECK(test, night(13, BENCH_NOW - BENCH_DAY, false));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 1);
    CHECK(test, bench_is_frozen(0, 11, 3, BENCH_NOW - 5 * BENCH_DAY));
    CHECK_EQ_I64(test, shifts_bench_entry(11)->end_utc, BENCH_NOW - 5 * BENCH_DAY + NIGHT_HOURS * BENCH_HOUR);
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 0);
    CHECK_EQ_U64(test, tick_count(BENCH_NOW + 2), 1);
    CHECK_EQ_U64(test, tick_count(BENCH_NOW + 2 + 31 * BENCH_DAY), 0);
    CHECK(test, shifts_bench_entry(10) == NULL);
    CHECK(test, shifts_bench_entry(13) == NULL);
}

static void t_an_event_exactly_31_days_old_is_still_frozen(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(10, BENCH_NOW - 31 * BENCH_DAY, true));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 1);
    CHECK_EQ_U64(test, shifts_bench_entry(10)->state, SHIFTS_ENTRY_FROZEN);
}

static void t_freezes_at_most_two_events_a_tick(ctest_t *test) {
    CHECK(test, world());
    for (unsigned index = 0; index < 5; index++) CHECK(test, night(20 + index, BENCH_NOW - (int64_t)(5 - index) * BENCH_DAY, true));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 2);
    CHECK(test, bench_is_frozen(0, 20, 3, BENCH_NOW - 5 * BENCH_DAY));
    CHECK(test, bench_is_frozen(1, 21, 3, BENCH_NOW - 4 * BENCH_DAY));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW + 1), 2);
    CHECK(test, bench_is_frozen(0, 22, 3, BENCH_NOW - 3 * BENCH_DAY));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW + 2), 1);
    CHECK(test, bench_is_frozen(0, 24, 3, BENCH_NOW - BENCH_DAY));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW + 3), 0);
    CHECK_EQ_U64(test, bench_roster()->n_events, 5);
}

static void t_a_second_tick_for_a_frozen_event_emits_nothing(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(11, BENCH_NOW - BENCH_HOUR, true));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 1);
    memcpy(&before, bench_roster(), sizeof before);
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 0);
    CHECK_EQ_U64(test, tick_count(BENCH_NOW + BENCH_DAY), 0);
    CHECK_EQ_MEM(test, bench_roster(), sizeof before, &before, sizeof before);
}

static void t_frozen_times_and_pay_stay_after_later_edits(ctest_t *test) {
    shifts_line lines[1] = {{BENCH_BARMAN, 1, -120, 0}};
    CHECK(test, world());
    CHECK(test, night(11, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_row(11, (shifts_place){BENCH_BARMAN, 1}, 0, BENCH_ALEX));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 1);
    CHECK(test, bench_defaults(3, lines, 1, BENCH_NOW));
    CHECK(test, bench_position(BENCH_BARMAN, "barman", 9900));
    CHECK(test, night(11, BENCH_NOW + 3 * BENCH_HOUR, false));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, shifts_bench_view(11, shown, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(test, shown[0].person, BENCH_ALEX);
    CHECK_EQ_I64(test, shown[0].start_utc, BENCH_NOW - 2 * BENCH_HOUR);
    CHECK_EQ_I64(test, shown[0].end_utc, BENCH_NOW + 5 * BENCH_HOUR);
    CHECK_EQ_I64(test, shown[0].pay_cents, 7000);
    CHECK_EQ_I64(test, shown[2].pay_cents, 6500);
}

static void t_the_freeze_drops_notes_of_keys_that_leave_the_view(ctest_t *test) {
    shifts_line lines[1] = {{BENCH_BARMAN, 2, -60, 60}};
    uint8_t identity[STAFF_ID_BYTES];
    CHECK(test, world());
    CHECK(test, night(12, BENCH_NOW + BENCH_HOUR, true));
    CHECK(test, bench_row(12, (shifts_place){BENCH_BARMAN, 1}, 0, 0));
    CHECK(test, bench_note(12, BENCH_BARMAN, 1, "keeps"));
    CHECK(test, bench_row(12, (shifts_place){BENCH_HOST, 1}, 0, 0));
    CHECK(test, bench_note(12, BENCH_HOST, 1, "goes"));
    CHECK(test, bench_defaults(3, lines, 1, BENCH_NOW));
    CHECK_EQ_U64(test, bench_roster()->n_notes, 2);
    CHECK_EQ_U64(test, tick_count(BENCH_NOW + BENCH_HOUR), 1);
    shifts_bench_id(identity, 12);
    CHECK_EQ_U64(test, bench_roster()->n_notes, 1);
    CHECK_EQ_U64(test, shifts_note_of(bench_roster(), identity, BENCH_BARMAN, 1).len, 5);
    CHECK_EQ_U64(test, shifts_note_of(bench_roster(), identity, BENCH_HOST, 1).len, 0);
    CHECK_EQ_U64(test, shifts_bench_entry(12)->n_rows, 2);
}

static void t_the_freeze_counts_the_entries_it_still_has_room_for(ctest_t *test) {
    CHECK(test, world());
    for (unsigned index = 0; index < SHIFTS_EVENTS_CAP - 1; index++) CHECK(test, bench_row(1000 + index, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0));
    CHECK(test, night(11, BENCH_NOW - 2 * BENCH_HOUR, true));
    CHECK(test, night(12, BENCH_NOW - BENCH_HOUR, true));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 1);
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 0);
    CHECK(test, shifts_bench_entry(11) != NULL);
    CHECK(test, shifts_bench_entry(12) == NULL);
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 0);
}

static void t_a_stored_event_count_past_the_limit_freezes_only_known_entries(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(11, BENCH_NOW - 2 * BENCH_HOUR, true));
    CHECK(test, night(12, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_row(11, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0));
    memcpy(&preset, bench_roster(), sizeof preset);
    preset.n_events = UINT32_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(shifts_bench_kit(), "staff.roster", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 1);
    CHECK(test, bench_is_frozen(0, 11, 3, BENCH_NOW - 2 * BENCH_HOUR));
    CHECK(test, shifts_bench_entry(12) == NULL);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(11, BENCH_NOW - 2 * BENCH_HOUR, true));
    CHECK(test, night(12, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_commit_calendar());
    memcpy(&before, bench_roster(), sizeof before);
    bench_refusing(true);
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW), EVTEST_REFUSED);
    CHECK_EQ_U64(test, evtest_kit_refusal(shifts_bench_kit()).reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK_EQ_MEM(test, bench_roster(), sizeof before, &before, sizeof before);
    CHECK(test, shifts_bench_entry(11) == NULL);
    CHECK(test, shifts_bench_entry(12) == NULL);
    bench_refusing(false);
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW + 1), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 2);
    CHECK(test, bench_is_frozen(0, 11, 3, BENCH_NOW - 2 * BENCH_HOUR));
    CHECK(test, bench_is_frozen(1, 12, 3, BENCH_NOW - BENCH_HOUR));
    CHECK_EQ_U64(test, shifts_bench_entry(11)->state, SHIFTS_ENTRY_FROZEN);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(11, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, night(12, BENCH_NOW - 45 * BENCH_DAY, true));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 1);
    CHECK(test, bench_is_frozen(0, 11, 3, BENCH_NOW - BENCH_HOUR));
    CHECK_EQ_U64(test, tick_count(BENCH_NOW - 20 * BENCH_DAY), 1);
    CHECK(test, bench_is_frozen(0, 12, 3, BENCH_NOW - 45 * BENCH_DAY));
    CHECK_EQ_U64(test, shifts_bench_entry(11)->state, SHIFTS_ENTRY_FROZEN);
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(11, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_commit_calendar());
    memcpy(&before, bench_roster(), sizeof before);
    CHECK_EQ_I64(test, bench_tick_us(INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
    CHECK_EQ_U64(test, bench_roster()->wake_s, CLOCKWAKE_UNKNOWN_S);
    before.wake_s = CLOCKWAKE_UNKNOWN_S;
    CHECK_EQ_MEM(test, bench_roster(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, tick_count(BENCH_NOW), 1);
}

static void t_a_tick_of_an_extreme_time_never_overflows(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(11, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, bench_tick_us(INT64_MAX), EVTEST_OK);
    CHECK_EQ_I64(test, bench_tick_us(INT64_MIN + 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_tick_us(-1), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
    CHECK(test, shifts_bench_entry(11) == NULL);
}

static void t_a_tick_without_its_state_emits_nothing(ctest_t *test) {
    clock_tick tick = {.missed = 0};
    direct_call call = {.kind = STAFF_CLOCK_TICK, .payload = &tick, .payload_bytes = sizeof tick,
                        .roster = bench_roster(), .calendar = shifts_bench_calendar(), .time_us = shifts_bench_seconds(BENCH_NOW)};
    CHECK(test, world());
    CHECK(test, night(11, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_commit_calendar());
    call.roster = NULL;
    shifts_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    call.roster = bench_roster();
    call.calendar = NULL;
    shifts_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    call.calendar = shifts_bench_calendar();
    shifts_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 2);
    CHECK_EQ_U64(test, sink.kinds[0], STAFF_SHIFTS_EVENT_FROZEN);
    CHECK_EQ_U64(test, sink.kinds[1], STAFF_CLOCK_WAKE);
}

CTEST_SUITE("shifts_freeze",
    {"a_tick_freezes_only_started_events_of_the_last_31_days", t_a_tick_freezes_only_started_events_of_the_last_31_days},
    {"an_event_exactly_31_days_old_is_still_frozen", t_an_event_exactly_31_days_old_is_still_frozen},
    {"freezes_at_most_two_events_a_tick", t_freezes_at_most_two_events_a_tick},
    {"a_second_tick_for_a_frozen_event_emits_nothing", t_a_second_tick_for_a_frozen_event_emits_nothing},
    {"frozen_times_and_pay_stay_after_later_edits", t_frozen_times_and_pay_stay_after_later_edits},
    {"the_freeze_drops_notes_of_keys_that_leave_the_view", t_the_freeze_drops_notes_of_keys_that_leave_the_view},
    {"the_freeze_counts_the_entries_it_still_has_room_for", t_the_freeze_counts_the_entries_it_still_has_room_for},
    {"a_stored_event_count_past_the_limit_freezes_only_known_entries",
     t_a_stored_event_count_past_the_limit_freezes_only_known_entries},
    {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
    {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
    {"a_step_of_unknown_time_decides_nothing_that_needs_it", t_a_step_of_unknown_time_decides_nothing_that_needs_it},
    {"a_tick_of_an_extreme_time_never_overflows", t_a_tick_of_an_extreme_time_never_overflows},
    {"a_tick_without_its_state_emits_nothing", t_a_tick_without_its_state_emits_nothing})
