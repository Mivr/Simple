#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

enum { FAR_EVENT = 1000 };

static shifts_roster before;
static shifts_roster after;
static shifts_roster preset;
static shifts_shift shown[SHIFTS_PER_EVENT];
static unsigned char payload[512];

static bool fill_all(void) {
    shifts_line line[1] = {{BENCH_HOST, 1, 0, 0}};
    char name[16];
    if (!shifts_bench_open()) return false;
    for (unsigned number = 1; number <= SHIFTS_POSITIONS_CAP; number++) {
        (void)snprintf(name, sizeof name, "position %u", number);
        if (!bench_position((uint8_t)number, name, 100)) return false;
    }
    for (unsigned series = 1; series <= SHIFTS_SERIES_CAP; series++) {
        if (!bench_defaults(series, line, 1, 0)) return false;
    }
    for (unsigned index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        if (!bench_row(FAR_EVENT + index, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0)) return false;
    }
    for (unsigned index = 0; index < SHIFTS_NOTES_CAP; index++) {
        if (!bench_note(FAR_EVENT + index / 16, BENCH_HOST, (uint8_t)(1 + index % 16), "invented note")) return false;
    }
    return true;
}

static bool unchanged_but_unapplied(unsigned unapplied) {
    memcpy(&after, bench_roster(), sizeof after);
    before.n_unapplied += unapplied;
    return memcmp(&before, &after, sizeof before) == 0;
}

static void fold_raw(uint16_t kind, const bench_payload *raw) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, raw->fixed, raw->fixed_bytes);
    if (raw->tail_bytes > 0) memcpy(payload + raw->fixed_bytes, raw->tail, raw->tail_bytes);
    shifts_bench_fold_into(bench_roster_to_change(), kind, payload, raw->fixed_bytes + raw->tail_bytes);
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    staff_position position = {.position = 33};
    staff_defaults defaults = {.line_count = SHIFTS_LINES_CAP + 1};
    staff_shift_row row = bench_row_fact(FAR_EVENT + 5000, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0);
    staff_note note = {.position = 0, .slot = 1, .note_bytes = 0};
    static const shifts_line lines[SHIFTS_LINES_CAP + 1] = {{1, 1, 0, 0}};
    CHECK(test, fill_all());
    memcpy(&before, bench_roster(), sizeof before);
    fold_raw(STAFF_SHIFTS_POSITION_SET, &(bench_payload){&position, sizeof position, NULL, 0});
    position.position = UINT8_MAX;
    fold_raw(STAFF_SHIFTS_POSITION_SET, &(bench_payload){&position, sizeof position, NULL, 0});
    fold_raw(STAFF_SHIFTS_DEFAULTS_SET, &(bench_payload){&defaults, sizeof defaults, lines, sizeof lines});
    shifts_bench_series_id(defaults.series, SHIFTS_SERIES_CAP + 5);
    defaults.line_count = 1;
    fold_raw(STAFF_SHIFTS_DEFAULTS_SET, &(bench_payload){&defaults, sizeof defaults, lines, sizeof lines[0]});
    fold_raw(STAFF_SHIFTS_ROW_SET, &(bench_payload){&row, sizeof row, NULL, 0});
    fold_raw(STAFF_SHIFTS_NOTE_SET, &(bench_payload){&note, sizeof note, NULL, 0});
    CHECK(test, unchanged_but_unapplied(6));
}

static void t_a_stored_defaults_set_with_a_short_tail_is_unapplied(ctest_t *test) {
    staff_defaults defaults = {.line_count = 3};
    shifts_line lines[3] = {{1, 1, 0, 0}, {2, 1, 0, 0}, {3, 1, 0, 0}};
    CHECK(test, shifts_bench_open());
    shifts_bench_series_id(defaults.series, 4);
    fold_raw(STAFF_SHIFTS_DEFAULTS_SET, &(bench_payload){&defaults, sizeof defaults, lines, 2 * sizeof lines[0]});
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 1);
    CHECK_EQ_U64(test, bench_roster()->n_series, 0);
    fold_raw(STAFF_SHIFTS_DEFAULTS_SET, &(bench_payload){&defaults, sizeof defaults, lines, sizeof lines});
    CHECK_EQ_U64(test, bench_roster()->n_series, 1);
}

static void t_a_stored_defaults_set_with_heads_past_the_limit_is_unapplied(ctest_t *test) {
    staff_defaults defaults = {.line_count = 2};
    shifts_line lines[2] = {{1, 255, 0, 0}, {2, 255, 0, 0}};
    shifts_line none[2] = {{1, 0, 0, 0}, {2, 0, 0, 0}};
    CHECK(test, shifts_bench_open());
    shifts_bench_series_id(defaults.series, 4);
    fold_raw(STAFF_SHIFTS_DEFAULTS_SET, &(bench_payload){&defaults, sizeof defaults, lines, sizeof lines});
    fold_raw(STAFF_SHIFTS_DEFAULTS_SET, &(bench_payload){&defaults, sizeof defaults, none, sizeof none});
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 2);
    CHECK_EQ_U64(test, bench_roster()->n_series, 0);
}

static void t_a_stored_note_longer_than_52_or_its_tail_is_unapplied(ctest_t *test) {
    staff_note note = {.position = BENCH_HOST, .slot = 1, .note_bytes = SHIFTS_NOTE_BYTES + 1};
    char text[SHIFTS_NOTE_BYTES + 1];
    memset(text, 'x', sizeof text);
    CHECK(test, shifts_bench_open());
    shifts_bench_id(note.event, 1);
    fold_raw(STAFF_SHIFTS_NOTE_SET, &(bench_payload){&note, sizeof note, text, sizeof text});
    note.note_bytes = 10;
    fold_raw(STAFF_SHIFTS_NOTE_SET, &(bench_payload){&note, sizeof note, text, 4});
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 2);
    CHECK_EQ_U64(test, bench_roster()->n_notes, 0);
    fold_raw(STAFF_SHIFTS_NOTE_SET, &(bench_payload){&note, sizeof note, text, 10});
    CHECK_EQ_U64(test, bench_roster()->n_notes, 1);
}

static void t_a_stored_row_count_past_the_array_is_read_as_sixteen(ctest_t *test) {
    shifts_event event;
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_row(2, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, BENCH_KIM));
    memcpy(&preset, bench_roster(), sizeof preset);
    for (unsigned index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        if (preset.event[index].state != SHIFTS_ENTRY_FREE) preset.event[index].n_rows = UINT8_MAX;
    }
    CHECK_EQ_I64(test, evtest_kit_preset(shifts_bench_kit(), "staff.roster", &preset, sizeof preset), EVTEST_OK);
    CHECK(test, bench_event_of(2, &event));
    CHECK(test, shifts_view(bench_roster(), &event, shown, SHIFTS_PER_EVENT) <= SHIFTS_PER_EVENT);
    CHECK(test, bench_drop_row(2, BENCH_DOOR, 1));
    CHECK(test, bench_row(2, (shifts_place){BENCH_HOST, 1}, STAFF_ROW_ADDED, 0));
    CHECK_EQ_U64(test, shifts_bench_entry(2)->n_rows, UINT8_MAX);
}

static void t_a_stored_head_count_past_the_lines_is_read_as_the_lines_held(ctest_t *test) {
    shifts_event event;
    CHECK(test, shifts_bench_scene());
    memcpy(&preset, bench_roster(), sizeof preset);
    preset.series[0].n_heads = UINT8_MAX;
    preset.series[0].n_lines = UINT8_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(shifts_bench_kit(), "staff.roster", &preset, sizeof preset), EVTEST_OK);
    CHECK(test, bench_event_of(1, &event));
    CHECK_EQ_U64(test, shifts_view(bench_roster(), &event, shown, SHIFTS_PER_EVENT), 3);
    CHECK(test, bench_frozen(1, 3, shifts_bench_start(1), shifts_bench_start(1) + BENCH_HOUR));
    CHECK(test, shifts_bench_entry(1)->n_rows <= SHIFTS_PER_EVENT);
}

static void t_a_view_of_an_event_at_the_edge_of_time_does_not_overflow(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_event(1, INT64_MAX, INT64_MIN));
    CHECK(test, bench_link(1, 3));
    CHECK(test, bench_commit_calendar());
    CHECK(test, bench_defaults(3, &(shifts_line){BENCH_HOST, 1, 1440, -1440}, 1, INT64_MIN / 1000000));
    CHECK_EQ_U64(test, shifts_bench_view(1, shown, SHIFTS_PER_EVENT), 1);
    CHECK_EQ_I64(test, shown[0].start_utc, INT64_MAX);
    CHECK_EQ_I64(test, shown[0].end_utc, INT64_MIN);
}

static void t_a_series_set_at_an_unknown_time_applies_from_the_beginning(ctest_t *test) {
    staff_defaults fact = {.line_count = 1};
    unsigned char bytes[sizeof fact + sizeof(shifts_line)];
    shifts_line line = {BENCH_HOST, 1, 0, 0};
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_positions());
    shifts_bench_series_id(fact.series, 9);
    memcpy(bytes, &fact, sizeof fact);
    memcpy(bytes + sizeof fact, &line, sizeof line);
    CHECK(test, shifts_bench_fold_at(STAFF_SHIFTS_DEFAULTS_SET, bytes, sizeof bytes, INT64_MIN));
    CHECK_EQ_I64(test, shifts_defaults_of(bench_roster(), fact.series)->since_utc, INT64_MIN);
    CHECK(test, bench_event(5, 0, BENCH_HOUR));
    CHECK(test, bench_link(5, 9));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_U64(test, shifts_bench_view(5, shown, SHIFTS_PER_EVENT), 1);
}

CTEST_SUITE("shifts_stored",
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"a_stored_defaults_set_with_a_short_tail_is_unapplied",
     t_a_stored_defaults_set_with_a_short_tail_is_unapplied},
    {"a_stored_defaults_set_with_heads_past_the_limit_is_unapplied",
     t_a_stored_defaults_set_with_heads_past_the_limit_is_unapplied},
    {"a_stored_note_longer_than_52_or_its_tail_is_unapplied",
     t_a_stored_note_longer_than_52_or_its_tail_is_unapplied},
    {"a_stored_row_count_past_the_array_is_read_as_sixteen", t_a_stored_row_count_past_the_array_is_read_as_sixteen},
    {"a_stored_head_count_past_the_lines_is_read_as_the_lines_held",
     t_a_stored_head_count_past_the_lines_is_read_as_the_lines_held},
    {"a_view_of_an_event_at_the_edge_of_time_does_not_overflow",
     t_a_view_of_an_event_at_the_edge_of_time_does_not_overflow},
    {"a_series_set_at_an_unknown_time_applies_from_the_beginning",
     t_a_series_set_at_an_unknown_time_applies_from_the_beginning})
