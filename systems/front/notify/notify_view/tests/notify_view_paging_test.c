#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"

enum { MANY = 400, BUDGET = 24000, RESERVE = 128 };

static char arguments[128];

static bool open_many(size_t count) {
    return view_bench_open() && view_bench_raise_many(count, view_bench_local("2026-12-01", 8, 0)) == (uint32_t)count;
}

static const char *list_from(size_t offset) {
    notify_answered list = view_bench_open_list((uint16_t)offset);
    return view_bench_ok(&list);
}

static const char *list_with(uint8_t show, const char *since, const char *until) {
    notify_answered list = view_bench_listing(show, since == NULL ? 0 : view_bench_day(since),
                                              until == NULL ? NOTIFY_VIEW_NO_UPPER_DAY : view_bench_day(until), 0);
    return view_bench_ok(&list);
}

static unsigned long first_id(const char *text) {
    return strtoul(view_bench_line(text, 1), NULL, 10);
}

static size_t shown_lines(const char *text) {
    size_t lines = view_bench_lines(text) - 1u;
    if (strstr(text, " not shown; call again with offset ") != NULL) lines--;
    return lines;
}

static void t_a_long_list_stops_within_the_budget_and_names_the_next_offset(ctest_t *test) {
    const char *text;
    size_t shown;
    char wanted[128];
    CHECK(test, open_many(MANY));
    text = list_from(0);
    shown = shown_lines(text);
    CHECK(test, view_bench_text_len() <= BUDGET);
    CHECK(test, shown > 100 && shown < MANY);
    snprintf(wanted, sizeof wanted, "%zu more notifications not shown; call again with offset %zu to see them.",
             (size_t)MANY - shown, shown);
    CHECK_EQ_STR(test, view_bench_line(text, shown + 1u), wanted);
    CHECK_EQ_STR(test, view_bench_line(text, 0), "400 open notifications, newest first.");
    CHECK_EQ_U64(test, first_id(text), MANY);
    CHECK(test, view_bench_text_len() + strlen(view_bench_line(text, 1)) + 1u > BUDGET - RESERVE);
}

static void t_offsets_continue_exactly_until_the_last_line(ctest_t *test) {
    size_t offset = 0;
    size_t pages = 0;
    CHECK(test, open_many(MANY));
    while (offset < MANY && pages < 10) {
        const char *text = list_from(offset);
        size_t shown = shown_lines(text);
        CHECK(test, view_bench_text_len() <= BUDGET);
        CHECK_EQ_U64(test, first_id(text), MANY - offset);
        CHECK_EQ_U64(test, strtoul(view_bench_line(text, shown), NULL, 10), MANY - offset - shown + 1u);
        offset += shown;
        pages++;
        CHECK_EQ_U64(test, strstr(text, "not shown") == NULL, offset == MANY);
    }
    CHECK_EQ_U64(test, offset, MANY);
    CHECK(test, pages >= 2);
}

static void t_one_line_left_is_counted_in_the_singular(ctest_t *test) {
    size_t found = 0;
    CHECK(test, open_many(MANY));
    for (size_t offset = 0; offset < MANY && found == 0; offset++) {
        const char *text = list_from(offset);
        size_t shown = shown_lines(text);
        if (offset + shown + 1u != MANY) continue;
        snprintf(arguments, sizeof arguments, "1 more notification not shown; call again with offset %zu to see them.",
                 offset + shown);
        CHECK_EQ_STR(test, view_bench_line(text, shown + 1u), arguments);
        found = offset + 1u;
    }
    CHECK(test, found > 0);
}

static void t_an_offset_at_or_past_the_end_shows_no_lines(ctest_t *test) {
    CHECK(test, open_many(3));
    CHECK_EQ_STR(test, list_from(3), "3 open notifications, newest first.\n");
    CHECK_EQ_STR(test, list_from(2048), "3 open notifications, newest first.\n");
    CHECK_EQ_U64(test, view_bench_lines(list_from(2)), 2);
    CHECK_EQ_U64(test, first_id(list_from(2)), 1);
}

static void t_the_header_counts_by_status(ctest_t *test) {
    CHECK(test, open_many(3));
    CHECK(test, view_bench_close(2, VB_ANA, view_bench_local("2026-12-02", 9, 0), NULL));
    CHECK_EQ_STR(test, view_bench_line(list_with(NOTIFY_SHOW_OPEN, NULL, NULL), 0), "2 open notifications, newest first.");
    CHECK_EQ_STR(test, view_bench_line(list_with(NOTIFY_SHOW_DONE, NULL, NULL), 0), "1 done notification, newest first.");
    CHECK_EQ_STR(test, view_bench_line(list_with(NOTIFY_SHOW_ALL, NULL, NULL), 0), "3 notifications, newest first.");
    CHECK_EQ_U64(test, first_id(list_with(NOTIFY_SHOW_DONE, NULL, NULL)), 2);
    CHECK(test, view_bench_open());
    CHECK_EQ_STR(test, list_with(NOTIFY_SHOW_OPEN, NULL, NULL), "0 open notifications.\n");
    CHECK_EQ_STR(test, list_with(NOTIFY_SHOW_ALL, NULL, NULL), "0 notifications.\n");
}

static uint32_t raise_at(int64_t utc, uint32_t number) {
    view_bench_raise raise = view_bench_numbered(NOTIFY_KIND_INVOICE_UNPAID, number, utc, "Edge");
    return view_bench_raise_one(&raise);
}

static void t_dates_bound_by_local_midnight_in_winter_and_summer(ctest_t *test) {
    CHECK(test, view_bench_open());
    CHECK_EQ_U64(test, raise_at(view_bench_local("2026-11-30", 23, 59), 1), 1);
    CHECK_EQ_U64(test, raise_at(view_bench_local("2026-12-01", 0, 0), 2), 2);
    CHECK_EQ_U64(test, raise_at(view_bench_local("2026-07-31", 23, 59), 3), 3);
    CHECK_EQ_U64(test, raise_at(view_bench_local("2026-08-01", 0, 0), 4), 4);
    CHECK_EQ_STR(test, view_bench_line(list_with(NOTIFY_SHOW_OPEN, NULL, "2026-11-30"), 0),
                 "3 open notifications raised up to 2026-11-30, newest first.");
    CHECK_EQ_U64(test, first_id(list_with(NOTIFY_SHOW_OPEN, NULL, "2026-11-30")), 4);
    CHECK_EQ_U64(test, first_id(list_with(NOTIFY_SHOW_OPEN, "2026-11-30", "2026-11-30")), 1);
    CHECK_EQ_STR(test, view_bench_line(list_with(NOTIFY_SHOW_OPEN, "2026-12-01", NULL), 0),
                 "1 open notification raised from 2026-12-01, newest first.");
    CHECK_EQ_STR(test, view_bench_line(list_with(NOTIFY_SHOW_OPEN, NULL, "2026-07-31"), 0),
                 "1 open notification raised up to 2026-07-31, newest first.");
    CHECK_EQ_U64(test, first_id(list_with(NOTIFY_SHOW_OPEN, NULL, "2026-07-31")), 3);
    CHECK_EQ_U64(test, first_id(list_with(NOTIFY_SHOW_OPEN, "2026-08-01", "2026-08-01")), 4);
}

CTEST_SUITE("notify_view_paging",
            {"a_long_list_stops_within_the_budget_and_names_the_next_offset",
             t_a_long_list_stops_within_the_budget_and_names_the_next_offset},
            {"offsets_continue_exactly_until_the_last_line", t_offsets_continue_exactly_until_the_last_line},
            {"one_line_left_is_counted_in_the_singular", t_one_line_left_is_counted_in_the_singular},
            {"an_offset_at_or_past_the_end_shows_no_lines", t_an_offset_at_or_past_the_end_shows_no_lines},
            {"the_header_counts_by_status", t_the_header_counts_by_status},
            {"dates_bound_by_local_midnight_in_winter_and_summer",
             t_dates_bound_by_local_midnight_in_winter_and_summer})
