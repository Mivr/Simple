#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

static shifts_roster before;

static bool prepare(void) {
    shifts_line lines[2] = {{BENCH_HOST, 1, -30, 0}, {BENCH_BARMAN, 2, -60, 60}};
    return shifts_bench_open() && bench_positions() && bench_defaults(5, lines, 2, 0);
}

static void t_event_frozen_copies_the_view_with_times_and_pay_fixed(ctest_t *test) {
    const shifts_entry *entry;
    CHECK(test, prepare());
    CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, 2}, 0, 12));
    CHECK(test, bench_note(1, BENCH_BARMAN, 2, "till close"));
    CHECK(test, bench_frozen(1, 5, 50000, 60000));
    entry = shifts_bench_entry(1);
    CHECK(test, entry != NULL);
    CHECK(test, entry->state == SHIFTS_ENTRY_FROZEN);
    CHECK_EQ_I64(test, entry->start_utc, 50000);
    CHECK_EQ_I64(test, entry->end_utc, 60000);
    CHECK_EQ_U64(test, entry->n_rows, 3);
    CHECK_EQ_U64(test, entry->row[0].position, BENCH_BARMAN);
    CHECK_EQ_U64(test, entry->row[1].person, 12);
    CHECK_EQ_U64(test, entry->row[1].flags, STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED);
    CHECK_EQ_I64(test, entry->row[1].start_offset, -60);
    CHECK_EQ_I64(test, entry->row[2].pay_cents, 6500);
    CHECK_EQ_U64(test, bench_roster()->n_notes, 1);
}

static void t_event_frozen_leaves_a_started_entry_and_drops_notes_of_gone_keys(ctest_t *test) {
    const shifts_entry *entry;
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_positions());
    CHECK(test, bench_row(1, (shifts_place){BENCH_HOST, 1}, 0, 0));
    CHECK(test, bench_note(1, BENCH_HOST, 1, "hidden overlay"));
    CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, 1}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_frozen(1, 0, 50000, 60000));
    entry = shifts_bench_entry(1);
    CHECK_EQ_U64(test, entry->n_rows, 1);
    CHECK_EQ_U64(test, entry->row[0].flags, STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED);
    CHECK_EQ_U64(test, bench_roster()->n_notes, 0);
    memcpy(&before, bench_roster(), sizeof before);
    CHECK(test, bench_frozen(1, 0, 70000, 80000));
    CHECK_EQ_MEM(test, bench_roster(), sizeof before, &before, sizeof before);
}

static void t_frozen_and_defaults_set_without_room_are_unapplied(ctest_t *test) {
    shifts_line line = {BENCH_HOST, 1, 0, 0};
    CHECK(test, shifts_bench_open());
    for (unsigned index = 0; index < SHIFTS_EVENTS_CAP; index++) CHECK(test, bench_row(1000 + index, (shifts_place){1, 1}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_frozen(5000, 0, 1, 2));
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 1);
    CHECK(test, shifts_bench_entry(5000) == NULL);
    for (unsigned series = 1; series <= SHIFTS_SERIES_CAP; series++) CHECK(test, bench_defaults(series, &line, 1, 0));
    CHECK_EQ_U64(test, bench_roster()->n_series, SHIFTS_SERIES_CAP);
    CHECK(test, bench_defaults(SHIFTS_SERIES_CAP + 1, &line, 1, 0));
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 2);
}

static void t_a_started_entry_keeps_its_rows_sorted_by_position_then_slot(ctest_t *test) {
    const shifts_entry *entry;
    CHECK(test, prepare());
    CHECK(test, bench_row(1, (shifts_place){BENCH_HOST, 1}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_row(1, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_frozen(1, 5, 50000, 60000));
    entry = shifts_bench_entry(1);
    CHECK_EQ_U64(test, entry->n_rows, 4);
    for (unsigned index = 1; index < entry->n_rows; index++) {
        const shifts_row *last = &entry->row[index - 1u];
        const shifts_row *row = &entry->row[index];
        CHECK(test, last->position < row->position || (last->position == row->position && last->slot < row->slot));
    }
}

static void t_a_freeze_of_a_stored_entry_with_more_rows_than_fit_keeps_sixteen(ctest_t *test) {
    shifts_line wide[1] = {{BENCH_BARMAN, 12, 0, 0}};
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_positions());
    CHECK(test, bench_defaults(7, wide, 1, 0));
    for (uint8_t slot = 13; slot < 13 + 8; slot++) CHECK(test, bench_row(1, (shifts_place){BENCH_DOOR, slot}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_frozen(1, 7, 50000, 60000));
    CHECK_EQ_U64(test, shifts_bench_entry(1)->n_rows, SHIFTS_PER_EVENT);
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 0);
}

CTEST_SUITE("shifts_frozen",
    {"event_frozen_copies_the_view_with_times_and_pay_fixed", t_event_frozen_copies_the_view_with_times_and_pay_fixed},
    {"event_frozen_leaves_a_started_entry_and_drops_notes_of_gone_keys",
     t_event_frozen_leaves_a_started_entry_and_drops_notes_of_gone_keys},
    {"frozen_and_defaults_set_without_room_are_unapplied", t_frozen_and_defaults_set_without_room_are_unapplied},
    {"a_started_entry_keeps_its_rows_sorted_by_position_then_slot",
     t_a_started_entry_keeps_its_rows_sorted_by_position_then_slot},
    {"a_freeze_of_a_stored_entry_with_more_rows_than_fit_keeps_sixteen",
     t_a_freeze_of_a_stored_entry_with_more_rows_than_fit_keeps_sixteen})
