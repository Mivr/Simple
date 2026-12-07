#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

static const char event_two[] = "calendar.event id=a5000000000000000000000000000002";
static const char event_five[] = "calendar.event id=a5000000000000000000000000000005";
static const char event_seven[] = "calendar.event id=a5000000000000000000000000000007";
static const char series_tag[] = " series=a5000000000000000000000000000009";

static dump_old_rc print_calendar(void) {
    dump_old_writer *writer = fx_writer();
    dump_old_calendar(writer);
    return dump_old_status(writer);
}

static void t_an_empty_calendar_dumps_its_counts_only(ctest_t *test) {
    dump_old_fx_reset();
    print_calendar();
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), "calendar.counts events=0 series=0 rejected=0");
}

static void t_one_line_per_event_in_the_order_of_the_event_id(ctest_t *test) {
    dump_old_fx_reset();
    fx_event(7, FX_FIRST_NIGHT + 7, "Seventh Night", "seventh-night");
    fx_event(2, FX_FIRST_NIGHT + 2, "Second Night", "second-night");
    fx_event(5, FX_FIRST_NIGHT + 5, "Fifth Night", "fifth-night");
    print_calendar();
    CHECK_EQ_U64(test, fx_count("calendar.event "), 3);
    CHECK(test, fx_ordered(event_two, event_five));
    CHECK(test, fx_ordered(event_five, event_seven));
    CHECK_EQ_STR(test, fx_line(dump_old_fx_line_count() - 1u), "calendar.counts events=3 series=0 rejected=0");
}

static void t_an_event_line_holds_every_stored_field(ctest_t *test) {
    dump_old_fx_reset();
    fx_event(2, 1796000000, "Second Night", "second-night");
    print_calendar();
    CHECK(test, fx_has("calendar.event id=a5000000000000000000000000000002 start=1796000000 end=1796003600 brand=1 "
                       "extra_brands=0 status=1 kind=1 flags=0 name=\"Second Night\" slug=\"second-night\""));
}

static void t_an_event_of_a_series_names_the_series(ctest_t *test) {
    dump_old_fx_reset();
    fx_event(2, 1796000000, "Second Night", "second-night");
    fx_series(9, "Friday Series");
    fx_event_series(2, 9);
    print_calendar();
    CHECK_EQ_U64(test, fx_count("calendar.series "), 1);
    CHECK(test, fx_has("calendar.series id=a5000000000000000000000000000009 name=\"Friday Series\""));
    CHECK_EQ_U64(test, fx_count(event_two), 1);
    CHECK(test, strstr(fx_line(0), series_tag) != NULL);
}

static void t_a_removed_event_is_not_printed_and_the_count_follows(ctest_t *test) {
    dump_old_fx_reset();
    fx_event(1, FX_FIRST_NIGHT, "First Night", "first-night");
    fx_event(2, FX_FIRST_NIGHT + 1, "Second Night", "second-night");
    fx_remove_event(1);
    print_calendar();
    CHECK_EQ_U64(test, fx_count("calendar.event "), 1);
    CHECK(test, fx_has("calendar.counts events=1 series=0 rejected=0"));
}

static void t_brands_print_by_number_and_unset_ones_are_skipped(ctest_t *test) {
    dump_old_fx_reset();
    fx_brand(3, "Third Brand", "https://events.example/c/");
    fx_brand(1, "First Brand", "https://events.example/a/");
    print_calendar();
    CHECK_EQ_U64(test, fx_count("calendar.brand "), 2);
    CHECK_EQ_STR(test, fx_line(0), "calendar.brand brand=1 name=\"First Brand\" url_base=\"https://events.example/a/\"");
    CHECK_EQ_STR(test, fx_line(1), "calendar.brand brand=3 name=\"Third Brand\" url_base=\"https://events.example/c/\"");
}

static void t_a_rejected_fact_is_counted_not_listed(ctest_t *test) {
    dump_old_fx_reset();
    fx_calendar_rejected(4);
    fx_calendar_rejected(4);
    print_calendar();
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), "calendar.counts events=0 series=0 rejected=2");
}

static void t_the_same_facts_dump_to_the_same_lines(ctest_t *test) {
    size_t first;
    dump_old_fx_reset();
    fx_event(3, FX_FIRST_NIGHT, "Third Night", "third-night");
    fx_event(1, FX_FIRST_NIGHT, "First Night", "first-night");
    print_calendar();
    first = dump_old_fx_line_count();
    CHECK_EQ_U64(test, first, 3);
    fx_clear_lines();
    print_calendar();
    CHECK_EQ_U64(test, dump_old_fx_line_count(), first);
}

static void t_a_missing_calendar_slice_fails_the_dump(ctest_t *test) {
    dump_old_fx_reset();
    fx_forget_slice(CLUB_SLICE_CALENDAR);
    CHECK_EQ_I64(test, print_calendar(), DUMP_OLD_SLICE);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

CTEST_SUITE("dump_old_calendar", {"an_empty_calendar_dumps_its_counts_only", t_an_empty_calendar_dumps_its_counts_only},
            {"one_line_per_event_in_the_order_of_the_event_id", t_one_line_per_event_in_the_order_of_the_event_id},
            {"an_event_line_holds_every_stored_field", t_an_event_line_holds_every_stored_field},
            {"an_event_of_a_series_names_the_series", t_an_event_of_a_series_names_the_series},
            {"a_removed_event_is_not_printed_and_the_count_follows",
             t_a_removed_event_is_not_printed_and_the_count_follows},
            {"brands_print_by_number_and_unset_ones_are_skipped", t_brands_print_by_number_and_unset_ones_are_skipped},
            {"a_rejected_fact_is_counted_not_listed", t_a_rejected_fact_is_counted_not_listed},
            {"the_same_facts_dump_to_the_same_lines", t_the_same_facts_dump_to_the_same_lines},
            {"a_missing_calendar_slice_fails_the_dump", t_a_missing_calendar_slice_fails_the_dump})
