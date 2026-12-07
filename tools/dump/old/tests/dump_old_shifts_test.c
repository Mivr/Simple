#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

static const char counts_empty[] = "shifts.counts events=0 series=0 notes=0 rejected=0 unapplied=0";

static dump_old_rc print_shifts(void) {
    dump_old_writer *writer = fx_writer();
    dump_old_shifts(writer);
    return dump_old_status(writer);
}

static void t_an_empty_roster_dumps_its_counts_only(ctest_t *test) {
    dump_old_fx_reset();
    CHECK_EQ_I64(test, print_shifts(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), counts_empty);
}

static void t_positions_print_by_number(ctest_t *test) {
    dump_old_fx_reset();
    fx_position(3, -1, "dj");
    fx_position(1, 7000, "barman");
    print_shifts();
    CHECK_EQ_STR(test, fx_line(0), "shifts.position number=1 pay_cents=7000 name=\"barman\"");
    CHECK_EQ_STR(test, fx_line(1), "shifts.position number=3 pay_cents=-1 name=\"dj\"");
}

static void t_a_default_set_prints_its_head_and_its_lines(ctest_t *test) {
    dump_old_fx_reset();
    fx_defaults(4, 1796000000, 2);
    print_shifts();
    CHECK_EQ_STR(test, fx_line(0), "shifts.defaults series=a5000000000000000000000000000004 since=1796000000 lines=2 heads=4");
    CHECK_EQ_STR(test, fx_line(1), "shifts.line series=a5000000000000000000000000000004 index=0 position=1 count=2 "
                                   "start_offset=0 end_offset=60");
    CHECK_EQ_STR(test, fx_line(2), "shifts.line series=a5000000000000000000000000000004 index=1 position=2 count=2 "
                                   "start_offset=-30 end_offset=61");
    CHECK_EQ_STR(test, fx_line(3), "shifts.counts events=0 series=1 notes=0 rejected=0 unapplied=0");
}

static void t_default_sets_print_in_the_order_of_the_series_id(ctest_t *test) {
    dump_old_fx_reset();
    fx_defaults(9, 1796000000, 1);
    fx_defaults(2, 1796000100, 1);
    print_shifts();
    CHECK(test, fx_ordered("shifts.defaults series=a5000000000000000000000000000002 ",
                           "shifts.defaults series=a5000000000000000000000000000009 "));
    CHECK_EQ_U64(test, fx_count("shifts.defaults "), 2);
}

static void t_a_shift_row_prints_under_its_event_by_position_and_slot(ctest_t *test) {
    dump_old_fx_reset();
    fx_shift_row(5, 2, 1, 11);
    fx_shift_row(5, 1, 2, 12);
    fx_shift_row(5, 1, 1, 13);
    print_shifts();
    CHECK_EQ_STR(test, fx_line(0), "shifts.event id=a5000000000000000000000000000005 start=0 end=0 state=1 rows=3");
    CHECK_EQ_STR(test, fx_line(1), "shifts.row event=a5000000000000000000000000000005 position=1 slot=1 flags=1 "
                                   "person=13 start_offset=-15 end_offset=90 pay_cents=2500");
    CHECK(test, fx_ordered("shifts.row event=a5000000000000000000000000000005 position=1 slot=2 ",
                           "shifts.row event=a5000000000000000000000000000005 position=2 slot=1 "));
}

static void t_events_print_in_the_order_of_the_event_id(ctest_t *test) {
    dump_old_fx_reset();
    fx_shift_row(7, 1, 1, 11);
    fx_shift_row(3, 1, 1, 11);
    print_shifts();
    CHECK(test, fx_ordered("shifts.event id=a5000000000000000000000000000003 ", "shifts.event id=a5000000000000000000000000000007 "));
    CHECK(test, fx_has("shifts.counts events=2 series=0 notes=0 rejected=0 unapplied=0"));
}

static void t_a_frozen_event_keeps_its_times_and_state(ctest_t *test) {
    dump_old_fx_reset();
    fx_shift_row(5, 1, 1, 11);
    fx_shift_freeze(5, 4, 1796000000);
    print_shifts();
    CHECK_EQ_U64(test, fx_count("shifts.event id=a5000000000000000000000000000005 start=1796000000 end=1796003600 state=2 "), 1);
}

static void t_notes_print_by_event_position_and_slot(ctest_t *test) {
    dump_old_fx_reset();
    fx_shift_row(5, 1, 1, 11);
    fx_shift_row(5, 1, 2, 12);
    fx_shift_note(5, 1, 2, "brings the \"keys\"");
    fx_shift_note(5, 1, 1, "opens");
    print_shifts();
    CHECK(test, fx_ordered("shifts.note event=a5000000000000000000000000000005 position=1 slot=1 text=\"opens\"",
                           "shifts.note event=a5000000000000000000000000000005 position=1 slot=2 text=\"brings the \\x22keys\\x22\""));
    CHECK(test, fx_has("shifts.counts events=1 series=0 notes=2 rejected=0 unapplied=0"));
}

static void t_rejected_and_unapplied_facts_are_counted_not_listed(ctest_t *test) {
    dump_old_fx_reset();
    fx_shifts_rejected(5);
    fx_position(0, 100, "nobody");
    print_shifts();
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), "shifts.counts events=0 series=0 notes=0 rejected=1 unapplied=1");
}

static void t_a_missing_staff_slice_fails_the_dump(ctest_t *test) {
    dump_old_fx_reset();
    fx_forget_slice(CLUB_SLICE_STAFF);
    CHECK_EQ_I64(test, print_shifts(), DUMP_OLD_SLICE);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

CTEST_SUITE("dump_old_shifts", {"an_empty_roster_dumps_its_counts_only", t_an_empty_roster_dumps_its_counts_only},
            {"positions_print_by_number", t_positions_print_by_number},
            {"a_default_set_prints_its_head_and_its_lines", t_a_default_set_prints_its_head_and_its_lines},
            {"default_sets_print_in_the_order_of_the_series_id", t_default_sets_print_in_the_order_of_the_series_id},
            {"a_shift_row_prints_under_its_event_by_position_and_slot",
             t_a_shift_row_prints_under_its_event_by_position_and_slot},
            {"events_print_in_the_order_of_the_event_id", t_events_print_in_the_order_of_the_event_id},
            {"a_frozen_event_keeps_its_times_and_state", t_a_frozen_event_keeps_its_times_and_state},
            {"notes_print_by_event_position_and_slot", t_notes_print_by_event_position_and_slot},
            {"rejected_and_unapplied_facts_are_counted_not_listed", t_rejected_and_unapplied_facts_are_counted_not_listed},
            {"a_missing_staff_slice_fails_the_dump", t_a_missing_staff_slice_fails_the_dump})
