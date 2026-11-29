#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/reqtool/tests/rtfx.h"

enum { WEEK = 7 * RTFX_DAY };

static bool opened(void) {
    return rtfx_open() && rtfx_people();
}

static const char *listed(uint32_t person, const char *args) {
    rtfx_as(person, RTFX_NOW);
    rtfx_call(REQTOOL_LIST_REQUESTS, args);
    return rtfx_text();
}

static void three_requests(void) {
    rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, RTFX_NOW - 9 * RTFX_DAY, "Remind me of my shifts", NULL);
    rtfx_new_request(REQTOOL_REPORT_BUG, RTFX_TEO, RTFX_NOW - 2 * RTFX_DAY, "Calendar shows last week's party", NULL);
    rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, RTFX_NOW - 2 * RTFX_DAY, "Export sales by weekday", NULL);
}

static void t_an_empty_list_says_zero_requests_match(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, listed(RTFX_MIRA, NULL), "0 requests match status=any kind=any author=anyone.\n");
    CHECK(test, !rtfx_is_error());
}

static void t_one_request_matches_in_the_singular(ctest_t *test) {
    CHECK(test, opened());
    rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, RTFX_NOW - RTFX_HOUR, "Show tonight's guest count", NULL);
    CHECK_EQ_STR(test, listed(RTFX_TEO, "{}"),
                 "1 request matches status=any kind=any author=anyone; showing 1-1, latest status change first.\n"
                 "R-1 feature idea since 2026-11-29 NEW: Show tonight's guest count | by Mira Dobreva on 2026-11-29 "
                 "| no comments\n");
}

static void t_the_latest_status_change_comes_first_then_the_higher_id(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK(test, rtfx_move(RTFX_TEO, RTFX_NOW - RTFX_HOUR, 1, "accepted", NULL));
    CHECK_EQ_STR(test, listed(RTFX_MIRA, NULL),
                 "3 requests match status=any kind=any author=anyone; showing 1-3, latest status change first.\n"
                 "R-1 feature accepted since 2026-11-29 (was idea) MOVED: Remind me of my shifts | by Mira Dobreva "
                 "on 2026-11-20 | no comments\n"
                 "R-3 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no "
                 "comments\n"
                 "R-2 bug reported since 2026-11-27 NEW: Calendar shows last week's party | by Teo Lazarov on "
                 "2026-11-27 | no comments\n");
}

static void t_comments_do_not_reorder_and_are_counted_with_the_last_date(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK(test, rtfx_comment(RTFX_TEO, RTFX_NOW - RTFX_HOUR, 2, "Seen it again tonight."));
    CHECK(test, rtfx_comment(RTFX_MIRA, RTFX_NOW - 3 * RTFX_DAY, 1, "Every Friday would do."));
    CHECK(test, rtfx_comment(RTFX_TEO, RTFX_NOW - RTFX_DAY, 1, "Agreed."));
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"kind\":\"feature\"}"),
                 "2 requests match status=any kind=feature author=anyone; showing 1-2, latest status change first.\n"
                 "R-3 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no "
                 "comments\n"
                 "R-1 feature idea since 2026-11-20: Remind me of my shifts | by Mira Dobreva on 2026-11-20 | 2 "
                 "comments, last 2026-11-28\n");
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"kind\":\"bug\"}"),
                 "1 request matches status=any kind=bug author=anyone; showing 1-1, latest status change first.\n"
                 "R-2 bug reported since 2026-11-27 NEW: Calendar shows last week's party | by Teo Lazarov on "
                 "2026-11-27 | 1 comment, last 2026-11-29\n");
}

static void t_new_and_moved_hold_for_exactly_seven_days(ctest_t *test) {
    CHECK(test, opened());
    rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, RTFX_NOW - WEEK, "Exactly a week old", NULL);
    rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, RTFX_NOW - WEEK - 1, "A second older", NULL);
    CHECK(test, rtfx_move(RTFX_TEO, RTFX_NOW - WEEK, 1, "planned", NULL));
    CHECK(test, rtfx_move(RTFX_TEO, RTFX_NOW - WEEK - 1, 2, "planned", NULL));
    CHECK_EQ_STR(test, listed(RTFX_MIRA, NULL),
                 "2 requests match status=any kind=any author=anyone; showing 1-2, latest status change first.\n"
                 "R-1 feature planned since 2026-11-22 (was idea) NEW MOVED: Exactly a week old | by Mira Dobreva on "
                 "2026-11-22 | no comments\n"
                 "R-2 feature planned since 2026-11-22 (was idea): A second older | by Mira Dobreva on 2026-11-22 | "
                 "no comments\n");
}

static void t_dates_are_local_dates(ctest_t *test) {
    CHECK(test, opened());
    rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, RTFX_NOW - 10 * RTFX_HOUR - 30 * 60, "Late idea", NULL);
    CHECK_EQ_STR(test, listed(RTFX_MIRA, NULL),
                 "1 request matches status=any kind=any author=anyone; showing 1-1, latest status change first.\n"
                 "R-1 feature idea since 2026-11-29 NEW: Late idea | by Mira Dobreva on 2026-11-29 | no comments\n");
}

static void t_a_status_word_of_either_kind_filters_both_kinds(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK(test, rtfx_move(RTFX_TEO, RTFX_NOW - RTFX_HOUR, 2, "fixed", NULL));
    CHECK(test, rtfx_move(RTFX_TEO, RTFX_NOW - 2 * RTFX_HOUR, 1, "implemented", NULL));
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"status\":\"Implemented\"}"),
                 "2 requests match status=implemented kind=any author=anyone; showing 1-2, latest status change "
                 "first.\n"
                 "R-2 bug fixed since 2026-11-29 (was reported) NEW MOVED: Calendar shows last week's party | by Teo "
                 "Lazarov on 2026-11-27 | no comments\n"
                 "R-1 feature implemented since 2026-11-29 (was idea) MOVED: Remind me of my shifts | by Mira Dobreva "
                 "on 2026-11-20 | no comments\n");
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"status\":\"reported\"}"),
                 "1 request matches status=reported kind=any author=anyone; showing 1-1, latest status change first.\n"
                 "R-3 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no "
                 "comments\n");
}

static void t_status_words_ignore_case_and_read_space_and_dash_as_underscore(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK(test, rtfx_move(RTFX_TEO, RTFX_NOW - RTFX_HOUR, 3, "In-Progress", NULL));
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"status\":\"IN PROGRESS\"}"),
                 "1 request matches status=in_progress kind=any author=anyone; showing 1-1, latest status change "
                 "first.\n"
                 "R-3 feature in_progress since 2026-11-29 (was idea) NEW MOVED: Export sales by weekday | by Mira "
                 "Dobreva on 2026-11-27 | no comments\n");
}

static void t_open_leaves_out_finished_requests(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK(test, rtfx_move(RTFX_TEO, RTFX_NOW - RTFX_HOUR, 2, "declined", "not this season"));
    CHECK(test, rtfx_move(RTFX_TEO, RTFX_NOW - RTFX_HOUR, 1, "duplicate", NULL) == false);
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"status\":\"open\",\"kind\":\"Feature\"}"),
                 "2 requests match status=open kind=feature author=anyone; showing 1-2, latest status change first.\n"
                 "R-3 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no "
                 "comments\n"
                 "R-1 feature idea since 2026-11-20: Remind me of my shifts | by Mira Dobreva on 2026-11-20 | no "
                 "comments\n");
}

static void t_mine_shows_only_the_callers_requests(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK_EQ_STR(test, listed(RTFX_TEO, "{\"mine\":true}"),
                 "1 request matches status=any kind=any author=you; showing 1-1, latest status change first.\n"
                 "R-2 bug reported since 2026-11-27 NEW: Calendar shows last week's party | by Teo Lazarov on "
                 "2026-11-27 | no comments\n");
    CHECK_EQ_STR(test, listed(RTFX_DARA, "{\"mine\":true}"), "0 requests match status=any kind=any author=you.\n");
    CHECK_EQ_STR(test, listed(RTFX_DARA, "{\"mine\":false,\"kind\":\"bug\",\"status\":\"open\"}"),
                 "1 request matches status=open kind=bug author=anyone; showing 1-1, latest status change first.\n"
                 "R-2 bug reported since 2026-11-27 NEW: Calendar shows last week's party | by Teo Lazarov on "
                 "2026-11-27 | no comments\n");
}

static void many_requests(uint32_t count) {
    uint32_t at;
    for (at = 1; at <= count; at++) {
        rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_TEO, RTFX_NOW - RTFX_DAY + at, rtfx_id(at), NULL);
    }
}

static const char *line_of(uint32_t id) {
    return rtfx_join(rtfx_join(rtfx_join(rtfx_id(id), " feature idea since 2026-11-28 NEW: "), rtfx_id(id)),
                     " | by Teo Lazarov on 2026-11-28 | no comments\n");
}

static void t_a_page_shows_twenty_and_says_how_many_more_and_which_offset(ctest_t *test) {
    uint32_t id;
    CHECK(test, opened());
    many_requests(45);
    rtfx_expect_begin("45 requests match status=any kind=any author=anyone; showing 1-20, latest status change "
                      "first.\n");
    for (id = 45; id > 25; id--) rtfx_expect_add(line_of(id));
    rtfx_expect_add("25 more requests not shown; call list_requests with offset 20 and the same filters to see "
                    "them.\n");
    CHECK_EQ_STR(test, listed(RTFX_MIRA, NULL), rtfx_expected());
}

static void t_the_last_page_has_no_more_line(ctest_t *test) {
    uint32_t id;
    CHECK(test, opened());
    many_requests(45);
    rtfx_expect_begin("45 requests match status=any kind=any author=anyone; showing 41-45, latest status change "
                      "first.\n");
    for (id = 5; id > 0; id--) rtfx_expect_add(line_of(id));
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"offset\":40}"), rtfx_expected());
}

static void t_one_more_request_is_named_in_the_singular(ctest_t *test) {
    CHECK(test, opened());
    many_requests(21);
    listed(RTFX_MIRA, NULL);
    CHECK(test, strstr(rtfx_text(), "showing 1-20,") != NULL);
    CHECK(test, strstr(rtfx_text(), "\n1 more request not shown; call list_requests with offset 20 and the same "
                                    "filters to see it.\n") != NULL);
}

static void t_an_offset_past_the_matches_names_the_range(ctest_t *test) {
    CHECK(test, opened());
    many_requests(45);
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"offset\":45}"), "offset must be an integer from 0 to 44\n");
    CHECK(test, rtfx_is_error());
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"offset\":-1}"), "offset must be an integer from 0 to 44\n");
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"kind\":\"bug\",\"offset\":1}"), "offset must be an integer from 0 to 0\n");
}

static void t_a_request_with_incomplete_text_is_marked_and_its_title_not_shown(ctest_t *test) {
    requests_open_t open;
    CHECK(test, opened());
    memset(&open, 0, sizeof open);
    open.at = RTFX_NOW - RTFX_HOUR;
    open.author = RTFX_MIRA;
    open.title_len = 5;
    open.kind = REQUESTS_FEATURE;
    CHECK(test, rtfx_command(REQUESTS_OPEN, &open, sizeof open));
    CHECK_EQ_STR(test, listed(RTFX_MIRA, NULL),
                 "1 request matches status=any kind=any author=anyone; showing 1-1, latest status change first.\n"
                 "R-1 feature idea since 2026-11-29 NEW INCOMPLETE: (title not fully received) | by Mira Dobreva on "
                 "2026-11-29 | no comments\n");
}

static void t_an_unnamed_person_is_shown_by_number(ctest_t *test) {
    CHECK(test, opened());
    rtfx_new_request(REQTOOL_REPORT_BUG, 9, RTFX_NOW - RTFX_HOUR, "Lights stay on", NULL);
    CHECK_EQ_STR(test, listed(RTFX_MIRA, NULL),
                 "1 request matches status=any kind=any author=anyone; showing 1-1, latest status change first.\n"
                 "R-1 bug reported since 2026-11-29 NEW: Lights stay on | by person 9 on 2026-11-29 | no comments\n");
}

static void t_a_duplicate_names_its_original(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    rtfx_as(RTFX_TEO, RTFX_NOW - RTFX_HOUR);
    CHECK(test, rtfx_call(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-3\",\"status\":\"duplicate\",\"duplicate_of\":1}"));
    CHECK_EQ_STR(test, listed(RTFX_MIRA, "{\"status\":\"duplicate\"}"),
                 "1 request matches status=duplicate kind=any author=anyone; showing 1-1, latest status change first.\n"
                 "R-3 feature duplicate of R-1 since 2026-11-29 (was idea) NEW MOVED: Export sales by weekday | by "
                 "Mira Dobreva on 2026-11-27 | no comments\n");
}

static void t_the_largest_page_stays_within_the_text_budget(ctest_t *test) {
    uint32_t at;
    CHECK(test, opened());
    for (at = 0; at < REQTOOL_PAGE; at++) {
        rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_DARA, RTFX_NOW, rtfx_repeat("ж", REQUESTS_TITLE_MAX / 2), NULL);
    }
    listed(RTFX_MIRA, NULL);
    CHECK(test, rtfx_text_len() < RTFX_TEXT_BUDGET);
    CHECK(test, !rtfx_is_error());
}

CTEST_SUITE("reqtool_list", {"an_empty_list_says_zero_requests_match", t_an_empty_list_says_zero_requests_match},
            {"one_request_matches_in_the_singular", t_one_request_matches_in_the_singular},
            {"the_latest_status_change_comes_first_then_the_higher_id",
             t_the_latest_status_change_comes_first_then_the_higher_id},
            {"comments_do_not_reorder_and_are_counted_with_the_last_date",
             t_comments_do_not_reorder_and_are_counted_with_the_last_date},
            {"new_and_moved_hold_for_exactly_seven_days", t_new_and_moved_hold_for_exactly_seven_days},
            {"dates_are_local_dates", t_dates_are_local_dates},
            {"a_status_word_of_either_kind_filters_both_kinds", t_a_status_word_of_either_kind_filters_both_kinds},
            {"status_words_ignore_case_and_read_space_and_dash_as_underscore",
             t_status_words_ignore_case_and_read_space_and_dash_as_underscore},
            {"open_leaves_out_finished_requests", t_open_leaves_out_finished_requests},
            {"mine_shows_only_the_callers_requests", t_mine_shows_only_the_callers_requests},
            {"a_page_shows_twenty_and_says_how_many_more_and_which_offset",
             t_a_page_shows_twenty_and_says_how_many_more_and_which_offset},
            {"the_last_page_has_no_more_line", t_the_last_page_has_no_more_line},
            {"one_more_request_is_named_in_the_singular", t_one_more_request_is_named_in_the_singular},
            {"an_offset_past_the_matches_names_the_range", t_an_offset_past_the_matches_names_the_range},
            {"a_request_with_incomplete_text_is_marked_and_its_title_not_shown",
             t_a_request_with_incomplete_text_is_marked_and_its_title_not_shown},
            {"an_unnamed_person_is_shown_by_number", t_an_unnamed_person_is_shown_by_number},
            {"a_duplicate_names_its_original", t_a_duplicate_names_its_original},
            {"the_largest_page_stays_within_the_text_budget", t_the_largest_page_stays_within_the_text_budget})
