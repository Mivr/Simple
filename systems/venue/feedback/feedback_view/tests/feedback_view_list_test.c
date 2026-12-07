#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

enum { NOW = VB_NOW, HOUR = VB_HOUR, DAY = VB_DAY };

static bool opened(void) {
    return view_bench_standard();
}

static bool listed(uint8_t word, uint8_t kind, uint32_t position, const char *text) {
    feedback_answered answered = view_bench_list(word, kind, position);
    return view_bench_says(&answered, text);
}

static bool shown(uint8_t word, uint8_t kind, uint32_t position) {
    feedback_answered answered = view_bench_list(word, kind, position);
    return view_bench_show(&answered);
}

static bool move(uint32_t person, uint32_t request, int64_t when, uint8_t status) {
    view_bench_move change = {.person = person, .request = request, .status = status, .when = when};
    return view_bench_move_to(&change);
}

static void three_requests(void) {
    (void)view_bench_feature(VB_MIRA, NOW - 9 * DAY, "Remind me of my shifts");
    (void)view_bench_bug(VB_TEO, NOW - 2 * DAY, "Calendar shows last week's party");
    (void)view_bench_feature(VB_MIRA, NOW - 2 * DAY, "Export sales by weekday");
}

static void t_an_empty_list_says_zero_requests_match(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, listed(FEEDBACK_WORD_ANY, 0, 0, "0 requests match status=any kind=any author=anyone.\n"));
}

static void t_one_request_matches_in_the_singular(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, NOW - HOUR, "Show tonight's guest count"), 1);
    CHECK(test, listed(FEEDBACK_WORD_ANY, 0, 0,
                       "1 request matches status=any kind=any author=anyone; showing 1-1, latest status change first.\n"
                       "R-1 feature idea since 2026-11-29 NEW: Show tonight's guest count | by Mira Dobreva on 2026-11-29 "
                       "| no comments\n"));
}

static void t_the_latest_status_change_comes_first_then_the_higher_id(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK(test, move(VB_TEO, 1, NOW - HOUR, FEEDBACK_STATUS_ACCEPTED));
    CHECK(test, listed(FEEDBACK_WORD_ANY, 0, 0,
                       "3 requests match status=any kind=any author=anyone; showing 1-3, latest status change first.\n"
                       "R-1 feature accepted since 2026-11-29 (was idea) MOVED: Remind me of my shifts | by Mira Dobreva "
                       "on 2026-11-20 | no comments\n"
                       "R-3 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no "
                       "comments\n"
                       "R-2 bug reported since 2026-11-27 NEW: Calendar shows last week's party | by Teo Lazarov on "
                       "2026-11-27 | no comments\n"));
}

static void t_comments_do_not_reorder_and_are_counted_with_the_last_date(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK(test, view_bench_comment(VB_TEO, 2, NOW - HOUR, "Seen it again tonight."));
    CHECK(test, view_bench_comment(VB_MIRA, 1, NOW - 3 * DAY, "Every Friday would do."));
    CHECK(test, view_bench_comment(VB_TEO, 1, NOW - DAY, "Agreed."));
    CHECK(test, listed(FEEDBACK_WORD_ANY, FEEDBACK_KIND_FEATURE, 0,
                       "2 requests match status=any kind=feature author=anyone; showing 1-2, latest status change first.\n"
                       "R-3 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no "
                       "comments\n"
                       "R-1 feature idea since 2026-11-20: Remind me of my shifts | by Mira Dobreva on 2026-11-20 | 2 "
                       "comments, last 2026-11-28\n"));
    CHECK(test, listed(FEEDBACK_WORD_ANY, FEEDBACK_KIND_BUG, 0,
                       "1 request matches status=any kind=bug author=anyone; showing 1-1, latest status change first.\n"
                       "R-2 bug reported since 2026-11-27 NEW: Calendar shows last week's party | by Teo Lazarov on "
                       "2026-11-27 | 1 comment, last 2026-11-29\n"));
}

static void t_new_and_moved_hold_for_exactly_seven_days(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, NOW - VB_WEEK, "Exactly a week old"), 1);
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, NOW - VB_WEEK - 1, "A second older"), 2);
    CHECK(test, move(VB_TEO, 1, NOW - VB_WEEK, FEEDBACK_STATUS_PLANNED));
    CHECK(test, move(VB_TEO, 2, NOW - VB_WEEK - 1, FEEDBACK_STATUS_PLANNED));
    CHECK(test, listed(FEEDBACK_WORD_ANY, 0, 0,
                       "2 requests match status=any kind=any author=anyone; showing 1-2, latest status change first.\n"
                       "R-1 feature planned since 2026-11-22 (was idea) NEW MOVED: Exactly a week old | by Mira Dobreva on "
                       "2026-11-22 | no comments\n"
                       "R-2 feature planned since 2026-11-22 (was idea): A second older | by Mira Dobreva on 2026-11-22 | "
                       "no comments\n"));
}

static void t_dates_are_local_dates(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, NOW - 10 * HOUR - 30 * 60, "Late idea"), 1);
    CHECK(test, listed(FEEDBACK_WORD_ANY, 0, 0,
                       "1 request matches status=any kind=any author=anyone; showing 1-1, latest status change first.\n"
                       "R-1 feature idea since 2026-11-29 NEW: Late idea | by Mira Dobreva on 2026-11-29 | no comments\n"));
}

static void t_a_status_word_of_either_kind_filters_both_kinds(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK(test, move(VB_TEO, 2, NOW - HOUR, FEEDBACK_STATUS_DONE) && move(VB_TEO, 1, NOW - 2 * HOUR, FEEDBACK_STATUS_DONE));
    CHECK(test, listed(FEEDBACK_WORD_IMPLEMENTED, 0, 0,
                       "2 requests match status=implemented kind=any author=anyone; showing 1-2, latest status change "
                       "first.\n"
                       "R-2 bug fixed since 2026-11-29 (was reported) NEW MOVED: Calendar shows last week's party | by Teo "
                       "Lazarov on 2026-11-27 | no comments\n"
                       "R-1 feature implemented since 2026-11-29 (was idea) MOVED: Remind me of my shifts | by Mira Dobreva "
                       "on 2026-11-20 | no comments\n"));
    CHECK(test, listed(FEEDBACK_WORD_REPORTED, 0, 0,
                       "1 request matches status=reported kind=any author=anyone; showing 1-1, latest status change first.\n"
                       "R-3 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no "
                       "comments\n"));
}

static void t_status_words_ignore_case_and_read_space_and_dash_as_underscore(ctest_t *test) {
    CHECK(test, opened());
    three_requests();
    CHECK(test, move(VB_TEO, 3, NOW - HOUR, FEEDBACK_STATUS_IN_PROGRESS));
    CHECK(test, listed(FEEDBACK_WORD_IN_PROGRESS, 0, 0,
                       "1 request matches status=in_progress kind=any author=anyone; showing 1-1, latest status change "
                       "first.\n"
                       "R-3 feature in_progress since 2026-11-29 (was idea) NEW MOVED: Export sales by weekday | by Mira "
                       "Dobreva on 2026-11-27 | no comments\n"));
}

static void t_open_leaves_out_finished_requests(ctest_t *test) {
    view_bench_move declined = {.person = VB_TEO, .request = 2, .status = FEEDBACK_STATUS_DECLINED, .when = NOW - HOUR,
                                .note = "not this season"};
    CHECK(test, opened());
    three_requests();
    CHECK(test, view_bench_move_to(&declined));
    CHECK(test, listed(FEEDBACK_WORD_OPEN, FEEDBACK_KIND_FEATURE, 0,
                       "2 requests match status=open kind=feature author=anyone; showing 1-2, latest status change first.\n"
                       "R-3 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no "
                       "comments\n"
                       "R-1 feature idea since 2026-11-20: Remind me of my shifts | by Mira Dobreva on 2026-11-20 | no "
                       "comments\n"));
    CHECK(test, listed(FEEDBACK_WORD_OPEN, FEEDBACK_KIND_BUG, 0, "0 requests match status=open kind=bug author=anyone.\n"));
}

static void t_mine_shows_only_the_callers_requests(ctest_t *test) {
    feedback_answered teo = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    feedback_answered dara = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    CHECK(test, opened());
    three_requests();
    teo.mine = 1;
    teo.call.ticket.person = VB_TEO;
    dara.mine = 1;
    dara.call.ticket.person = VB_DARA;
    CHECK(test, view_bench_says(&teo,
                                "1 request matches status=any kind=any author=you; showing 1-1, latest status change first.\n"
                                "R-2 bug reported since 2026-11-27 NEW: Calendar shows last week's party | by Teo Lazarov on "
                                "2026-11-27 | no comments\n"));
    CHECK(test, view_bench_says(&dara, "0 requests match status=any kind=any author=you.\n"));
    CHECK(test, listed(FEEDBACK_WORD_OPEN, FEEDBACK_KIND_BUG, 0,
                       "1 request matches status=open kind=bug author=anyone; showing 1-1, latest status change first.\n"
                       "R-2 bug reported since 2026-11-27 NEW: Calendar shows last week's party | by Teo Lazarov on "
                       "2026-11-27 | no comments\n"));
}

static void many_requests(uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        (void)view_bench_feature(VB_TEO, NOW - DAY + number, view_bench_id(number));
    }
}

static const char *line_of(uint32_t request) {
    return view_bench_join(view_bench_join(view_bench_join(view_bench_id(request), " feature idea since 2026-11-28 NEW: "),
                                           view_bench_id(request)),
                           " | by Teo Lazarov on 2026-11-28 | no comments\n");
}

static void t_a_page_shows_twenty_and_says_how_many_more_and_which_offset(ctest_t *test) {
    static char expected[8192];
    CHECK(test, opened());
    many_requests(45);
    strcpy(expected, "45 requests match status=any kind=any author=anyone; showing 1-20, latest status change first.\n");
    for (uint32_t request = 45; request > 25; request--) strcat(expected, line_of(request));
    strcat(expected, "25 more requests not shown; call list_requests with offset 20 and the same filters to see them.\n");
    CHECK(test, listed(FEEDBACK_WORD_ANY, 0, 0, expected));
}

static void t_the_last_page_has_no_more_line(ctest_t *test) {
    static char expected[4096];
    CHECK(test, opened());
    many_requests(45);
    strcpy(expected, "45 requests match status=any kind=any author=anyone; showing 41-45, latest status change first.\n");
    for (uint32_t request = 5; request > 0; request--) strcat(expected, line_of(request));
    CHECK(test, listed(FEEDBACK_WORD_ANY, 0, 40, expected));
}

static void t_one_more_request_is_named_in_the_singular(ctest_t *test) {
    CHECK(test, opened());
    many_requests(21);
    CHECK(test, shown(FEEDBACK_WORD_ANY, 0, 0));
    CHECK(test, feedback_view_bench_has("showing 1-20,"));
    CHECK(test, feedback_view_bench_has("\n1 more request not shown; call list_requests with offset 20 and the same filters to see it.\n"));
}

static void t_an_offset_past_the_matches_names_the_range(ctest_t *test) {
    feedback_answered answered = view_bench_list(FEEDBACK_WORD_ANY, 0, 45);
    CHECK(test, opened());
    many_requests(45);
    CHECK(test, view_bench_fails(&answered, "offset must be an integer from 0 to 44\n"));
    answered = view_bench_list(FEEDBACK_WORD_ANY, FEEDBACK_KIND_BUG, 1);
    CHECK(test, view_bench_fails(&answered, "offset must be an integer from 0 to 0\n"));
    CHECK(test, shown(FEEDBACK_WORD_ANY, 0, 44));
    CHECK(test, feedback_view_bench_starts("45 requests match status=any kind=any author=anyone; showing 45-45,"));
}

static void t_a_request_with_incomplete_text_is_marked_and_its_title_not_shown(ctest_t *test) {
    view_bench_new request = {.author = VB_MIRA, .kind = FEEDBACK_KIND_FEATURE, .missing = FEEDBACK_MISSING_TITLE, .when = NOW - HOUR};
    CHECK(test, opened());
    CHECK_EQ_U64(test, feedback_view_bench_request(&request), 1);
    CHECK(test, listed(FEEDBACK_WORD_ANY, 0, 0,
                       "1 request matches status=any kind=any author=anyone; showing 1-1, latest status change first.\n"
                       "R-1 feature idea since 2026-11-29 NEW INCOMPLETE: (title not fully received) | by Mira Dobreva on "
                       "2026-11-29 | no comments\n"));
}

static void t_an_unnamed_person_is_shown_by_number(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_U64(test, view_bench_bug(9, NOW - HOUR, "Lights stay on"), 1);
    CHECK(test, listed(FEEDBACK_WORD_ANY, 0, 0,
                       "1 request matches status=any kind=any author=anyone; showing 1-1, latest status change first.\n"
                       "R-1 bug reported since 2026-11-29 NEW: Lights stay on | by person 9 on 2026-11-29 | no comments\n"));
}

static void t_a_duplicate_names_its_original(ctest_t *test) {
    view_bench_move copy = {.person = VB_TEO, .request = 3, .status = FEEDBACK_STATUS_DUPLICATE, .duplicate_of = 1,
                            .when = NOW - HOUR};
    CHECK(test, opened());
    three_requests();
    CHECK(test, view_bench_move_to(&copy));
    CHECK(test, listed(FEEDBACK_WORD_DUPLICATE, 0, 0,
                       "1 request matches status=duplicate kind=any author=anyone; showing 1-1, latest status change first.\n"
                       "R-3 feature duplicate of R-1 since 2026-11-29 (was idea) NEW MOVED: Export sales by weekday | by "
                       "Mira Dobreva on 2026-11-27 | no comments\n"));
}

static void t_the_largest_page_stays_within_the_text_budget(ctest_t *test) {
    core_str_t text;
    bool is_error = true;
    CHECK(test, opened());
    for (uint32_t number = 0; number < FEEDBACK_VIEW_PAGE; number++) {
        (void)view_bench_feature(VB_DARA, NOW, view_bench_repeat("\xD0\xB6", FEEDBACK_TITLE_MAX / 2));
    }
    CHECK(test, shown(FEEDBACK_WORD_ANY, 0, 0));
    CHECK(test, feedback_view_bench_rendered(&text, &is_error));
    CHECK(test, text.len < FEEDBACK_VIEW_TEXT_BUDGET && !is_error);
}

CTEST_SUITE("feedback_view_list", {"an_empty_list_says_zero_requests_match", t_an_empty_list_says_zero_requests_match},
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
