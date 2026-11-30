#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerttool/tests/atfx.h"

enum { MANY = 400, BUDGET = 24000, RESERVE = 128 };

static char g_args[128];

static bool open_many(size_t count) {
    return atfx_open(atfx_local("2026-12-10", 12, 0)) && atfx_raise_many(count, atfx_local("2026-12-01", 8, 0)) ==
                                                              (uint32_t)count;
}

static const char *list_from(size_t offset) {
    snprintf(g_args, sizeof g_args, "{\"offset\":%zu}", offset);
    return atfx_ok("list_notifications", g_args);
}

static unsigned long first_id(const char *text) {
    return strtoul(atfx_line(text, 1), NULL, 10);
}

static size_t shown_lines(const char *text) {
    size_t lines = atfx_lines(text) - 1u;
    if (strstr(text, " not shown; call again with offset ") != NULL) lines--;
    return lines;
}

static void t_a_long_list_stops_within_the_budget_and_names_the_next_offset(ctest_t *t) {
    const char *text;
    size_t shown;
    char expected[128];
    CHECK(t, open_many(MANY));
    text = atfx_ok("list_notifications", "{}");
    shown = shown_lines(text);
    CHECK(t, atfx_text_len() <= BUDGET);
    CHECK(t, shown > 100 && shown < MANY);
    snprintf(expected, sizeof expected, "%zu more notifications not shown; call again with offset %zu to see them.",
             (size_t)MANY - shown, shown);
    CHECK_EQ_STR(t, atfx_line(text, shown + 1u), expected);
    CHECK_EQ_STR(t, atfx_line(text, 0), "400 open notifications, newest first.");
    CHECK_EQ_U64(t, first_id(text), MANY);
    CHECK(t, atfx_text_len() + strlen(atfx_line(text, 1)) + 1u > BUDGET - RESERVE);
}

static void t_offsets_continue_exactly_until_the_last_line(ctest_t *t) {
    size_t offset = 0, pages = 0;
    CHECK(t, open_many(MANY));
    while (offset < MANY && pages < 10) {
        const char *text = list_from(offset);
        size_t shown = shown_lines(text);
        CHECK(t, atfx_text_len() <= BUDGET);
        CHECK_EQ_U64(t, first_id(text), MANY - offset);
        CHECK_EQ_U64(t, strtoul(atfx_line(text, shown), NULL, 10), MANY - offset - shown + 1u);
        offset += shown;
        pages++;
        CHECK_EQ_U64(t, strstr(text, "not shown") == NULL, offset == MANY);
    }
    CHECK_EQ_U64(t, offset, MANY);
    CHECK(t, pages >= 2);
}

static void t_one_line_left_is_counted_in_the_singular(ctest_t *t) {
    size_t offset, found = 0;
    CHECK(t, open_many(MANY));
    for (offset = 0; offset < MANY && found == 0; offset++) {
        const char *text = list_from(offset);
        size_t shown = shown_lines(text);
        if (offset + shown + 1u != MANY) continue;
        snprintf(g_args, sizeof g_args, "1 more notification not shown; call again with offset %zu to see them.",
                 offset + shown);
        CHECK_EQ_STR(t, atfx_line(text, shown + 1u), g_args);
        found = offset + 1u;
    }
    CHECK(t, found > 0);
}

static void t_an_offset_at_or_past_the_end_shows_no_lines(ctest_t *t) {
    CHECK(t, open_many(3));
    CHECK_EQ_STR(t, list_from(3), "3 open notifications, newest first.\n");
    CHECK_EQ_STR(t, list_from(2048), "3 open notifications, newest first.\n");
    CHECK_EQ_U64(t, atfx_lines(list_from(2)), 2);
    CHECK_EQ_U64(t, first_id(list_from(2)), 1);
}

static void t_the_header_counts_by_status(ctest_t *t) {
    CHECK(t, open_many(3));
    CHECK(t, atfx_close(2, ATFX_ANA, atfx_local("2026-12-02", 9, 0), NULL));
    CHECK_EQ_STR(t, atfx_line(atfx_ok("list_notifications", "{}"), 0), "2 open notifications, newest first.");
    CHECK_EQ_STR(t, atfx_line(atfx_ok("list_notifications", "{\"status\":\"done\"}"), 0),
                 "1 done notification, newest first.");
    CHECK_EQ_STR(t, atfx_line(atfx_ok("list_notifications", "{\"status\":\"all\"}"), 0),
                 "3 notifications, newest first.");
    CHECK_EQ_U64(t, first_id(atfx_ok("list_notifications", "{\"status\":\"done\"}")), 2);
    CHECK(t, atfx_open(atfx_local("2026-12-10", 12, 0)));
    CHECK_EQ_STR(t, atfx_ok("list_notifications", "{}"), "0 open notifications.\n");
    CHECK_EQ_STR(t, atfx_ok("list_notifications", "{\"status\":\"all\"}"), "0 notifications.\n");
}

static uint32_t raise_at(int64_t utc, uint32_t number) {
    atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_INVOICE_UNPAID, number, utc, "Edge");
    return atfx_raise(&raise);
}

static void t_dates_bound_by_local_midnight_in_winter_and_summer(ctest_t *t) {
    CHECK(t, atfx_open(atfx_local("2026-12-10", 12, 0)));
    CHECK_EQ_U64(t, raise_at(atfx_local("2026-11-30", 23, 59), 1), 1);
    CHECK_EQ_U64(t, raise_at(atfx_local("2026-12-01", 0, 0), 2), 2);
    CHECK_EQ_U64(t, raise_at(atfx_local("2026-07-31", 23, 59), 3), 3);
    CHECK_EQ_U64(t, raise_at(atfx_local("2026-08-01", 0, 0), 4), 4);
    CHECK_EQ_STR(t, atfx_line(atfx_ok("list_notifications", "{\"to_date\":\"2026-11-30\"}"), 0),
                 "3 open notifications raised up to 2026-11-30, newest first.");
    CHECK_EQ_U64(t, first_id(atfx_ok("list_notifications", "{\"to_date\":\"2026-11-30\"}")), 4);
    CHECK_EQ_U64(t, first_id(atfx_ok("list_notifications", "{\"from_date\":\"2026-11-30\",\"to_date\":"
                                                           "\"2026-11-30\"}")),
                 1);
    CHECK_EQ_STR(t, atfx_line(atfx_ok("list_notifications", "{\"from_date\":\"2026-12-01\"}"), 0),
                 "1 open notification raised from 2026-12-01, newest first.");
    CHECK_EQ_STR(t, atfx_line(atfx_ok("list_notifications", "{\"to_date\":\"2026-07-31\"}"), 0),
                 "1 open notification raised up to 2026-07-31, newest first.");
    CHECK_EQ_U64(t, first_id(atfx_ok("list_notifications", "{\"to_date\":\"2026-07-31\"}")), 3);
    CHECK_EQ_U64(t, first_id(atfx_ok("list_notifications", "{\"from_date\":\"2026-08-01\",\"to_date\":"
                                                           "\"2026-08-01\"}")),
                 4);
}

CTEST_SUITE("alerttool_paging",
            {"a_long_list_stops_within_the_budget_and_names_the_next_offset",
             t_a_long_list_stops_within_the_budget_and_names_the_next_offset},
            {"offsets_continue_exactly_until_the_last_line", t_offsets_continue_exactly_until_the_last_line},
            {"one_line_left_is_counted_in_the_singular", t_one_line_left_is_counted_in_the_singular},
            {"an_offset_at_or_past_the_end_shows_no_lines", t_an_offset_at_or_past_the_end_shows_no_lines},
            {"the_header_counts_by_status", t_the_header_counts_by_status},
            {"dates_bound_by_local_midnight_in_winter_and_summer",
             t_dates_bound_by_local_midnight_in_winter_and_summer})
