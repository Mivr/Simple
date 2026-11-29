#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/reqtool/tests/rtfx.h"

enum { MINUTE = 60, START = RTFX_NOW - 9 * RTFX_DAY, SUMMER_MORNING_UTC = 1782898200 };

static bool opened(void) {
    return rtfx_open() && rtfx_people();
}

static const char *shown(uint32_t id) {
    rtfx_call_id(REQTOOL_GET_REQUEST, RTFX_DARA, RTFX_NOW, id);
    return rtfx_text();
}

static const char *shown_from(uint32_t id, const char *from) {
    rtfx_as(RTFX_DARA, RTFX_NOW);
    rtfx_args_begin();
    rtfx_args_str("id", rtfx_id(id));
    rtfx_args_number("comments_from", from);
    rtfx_call(REQTOOL_GET_REQUEST, rtfx_args_end());
    return rtfx_text();
}

static bool edit_body(uint32_t person, int64_t at, uint32_t id, const char *body) {
    rtfx_as(person, at);
    rtfx_args_begin();
    rtfx_args_str("id", rtfx_id(id));
    rtfx_args_str("body", body);
    return rtfx_call(REQTOOL_EDIT_REQUEST, rtfx_args_end()) && !rtfx_is_error();
}

static bool feature_story(void) {
    return rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, START + 6 * RTFX_HOUR + 2 * MINUTE,
                            "Export sales by weekday",
                            "I would like to see the sales of each weekday for the last three months,\nto plan the bar "
                            "staff.") == 1 &&
           edit_body(RTFX_MIRA, START + RTFX_DAY - 2 * RTFX_HOUR, 1,
                     "I would like to see the sales of each weekday\r\nfor the last three months, to plan the bar "
                     "staff.") &&
           rtfx_move(RTFX_TEO, START + 2 * RTFX_DAY, 1, "accepted", "good idea") &&
           rtfx_comment(RTFX_TEO, START + 3 * RTFX_DAY + RTFX_HOUR, 1, "Per night or per calendar day?") &&
           rtfx_comment(RTFX_MIRA, START + 3 * RTFX_DAY + 5 * RTFX_HOUR / 2, 1,
                        "Per night.\nThe night starts at noon.") &&
           rtfx_move(RTFX_TEO, START + 7 * RTFX_DAY - 50 * MINUTE, 1, "planned", NULL) &&
           rtfx_move(RTFX_DARA, START + 8 * RTFX_DAY, 1, "in progress", NULL) &&
           rtfx_move(RTFX_TEO, RTFX_NOW - RTFX_HOUR, 1, "implemented", "done in the December release");
}

static void t_a_feature_from_idea_to_implemented_shows_its_whole_history(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, feature_story());
    CHECK_EQ_STR(test, shown(1),
                 "R-1 feature: Export sales by weekday\n"
                 "Status: implemented since 2026-11-29 11:00, set by Teo Lazarov\n"
                 "Author: Mira Dobreva, created 2026-11-20 18:02, last edited 2026-11-21 10:00\n"
                 "Body:\n"
                 "  I would like to see the sales of each weekday\n"
                 "  for the last three months, to plan the bar staff.\n"
                 "History (6):\n"
                 "- 2026-11-20 18:02 Mira Dobreva: created as idea\n"
                 "- 2026-11-21 10:00 Mira Dobreva: edited the body\n"
                 "- 2026-11-22 12:00 Teo Lazarov: idea -> accepted; note: good idea\n"
                 "- 2026-11-27 11:10 Teo Lazarov: accepted -> planned\n"
                 "- 2026-11-28 12:00 Дара Петкова: planned -> in_progress\n"
                 "- 2026-11-29 11:00 Teo Lazarov: in_progress -> implemented; note: done in the December release\n"
                 "Comments 1-2 of 2, oldest first:\n"
                 "- 2026-11-23 13:00 Teo Lazarov: Per night or per calendar day?\n"
                 "- 2026-11-23 14:30 Mira Dobreva: Per night.\n"
                 "  The night starts at noon.\n");
    CHECK(test, !rtfx_is_error());
}

static bool bug_story(void) {
    return rtfx_new_request(REQTOOL_REPORT_BUG, RTFX_TEO, START, "Card reader beeps twice",
                            "Pay by card at the bar.\nThe reader beeps twice and shows nothing.") == 1 &&
           rtfx_move(RTFX_MIRA, START + RTFX_HOUR, 1, "confirmed", NULL) &&
           rtfx_comment(RTFX_DARA, START + 2 * RTFX_HOUR, 1, "Same at the door.") &&
           rtfx_move(RTFX_MIRA, START + RTFX_DAY, 1, "in_progress", "cable swapped") &&
           rtfx_move(RTFX_TEO, START + 2 * RTFX_DAY, 1, "fixed", NULL);
}

static void t_a_bug_from_reported_to_fixed_speaks_the_words_of_a_bug(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, bug_story());
    CHECK_EQ_STR(test, rtfx_text(),
                 "Status of R-1: in_progress -> fixed.\n"
                 "R-1 bug fixed since 2026-11-22 (was in_progress) NEW MOVED: Card reader beeps twice | by Teo "
                 "Lazarov on 2026-11-20 | 1 comment, last 2026-11-20\n");
    CHECK_EQ_STR(test, shown(1),
                 "R-1 bug: Card reader beeps twice\n"
                 "Status: fixed since 2026-11-22 12:00, set by Teo Lazarov\n"
                 "Author: Teo Lazarov, created 2026-11-20 12:00\n"
                 "Body:\n"
                 "  Pay by card at the bar.\n"
                 "  The reader beeps twice and shows nothing.\n"
                 "History (4):\n"
                 "- 2026-11-20 12:00 Teo Lazarov: created as reported\n"
                 "- 2026-11-20 13:00 Mira Dobreva: reported -> confirmed\n"
                 "- 2026-11-21 12:00 Mira Dobreva: confirmed -> in_progress; note: cable swapped\n"
                 "- 2026-11-22 12:00 Teo Lazarov: in_progress -> fixed\n"
                 "Comments 1-1 of 1, oldest first:\n"
                 "- 2026-11-20 14:00 Дара Петкова: Same at the door.\n");
}

static void t_a_duplicate_shows_the_status_of_its_original(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, START, "Export sales by weekday", NULL) == 1);
    CHECK(test,
          rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_DARA, START + RTFX_HOUR, "Sales per weekday", NULL) == 2);
    CHECK(test, rtfx_move(RTFX_TEO, START + RTFX_DAY, 1, "planned", NULL));
    rtfx_as(RTFX_TEO, START + 2 * RTFX_DAY);
    CHECK(test, rtfx_call(REQTOOL_SET_REQUEST_STATUS,
                          "{\"id\":\"R-2\",\"status\":\"duplicate\",\"duplicate_of\":\"R-1\"}"));
    CHECK_EQ_STR(test, shown(2),
                 "R-2 feature: Sales per weekday\n"
                 "Status: duplicate of R-1 (now planned) since 2026-11-22 12:00, set by Teo Lazarov\n"
                 "Author: Дара Петкова, created 2026-11-20 13:00\n"
                 "Body: none\n"
                 "History (2):\n"
                 "- 2026-11-20 13:00 Дара Петкова: created as idea\n"
                 "- 2026-11-22 12:00 Teo Lazarov: idea -> duplicate of R-1\n"
                 "Comments: none\n");
}

static void t_the_history_shows_the_creation_and_the_latest_twenty_changes(ctest_t *test) {
    int64_t step;
    CHECK(test, opened());
    CHECK(test, rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, START, "Swinging statuses", NULL) == 1);
    for (step = 1; step <= 22; step++) {
        CHECK(test, rtfx_move(RTFX_TEO, START + step * MINUTE, 1, step % 2 == 1 ? "planned" : "accepted", NULL));
    }
    shown(1);
    CHECK(test, strstr(rtfx_text(), "History (23):\n- 2026-11-20 12:00 Mira Dobreva: created as idea\n- (2 earlier "
                                    "changes not shown)\n- 2026-11-20 12:03 Teo Lazarov: accepted -> "
                                    "planned\n") != NULL);
    CHECK(test, strstr(rtfx_text(), "- 2026-11-20 12:22 Teo Lazarov: planned -> accepted\nComments: none\n") != NULL);
    CHECK(test, strstr(rtfx_text(), "12:02 Teo") == NULL);
}

static void comments(uint32_t count) {
    uint32_t at;
    for (at = 1; at <= count; at++) rtfx_comment(RTFX_TEO, START + at * MINUTE, 1, rtfx_id(at));
}

static const char *comment_line(uint32_t at) {
    const char *minute = rtfx_join(at < 10 ? "0" : "", rtfx_id(at) + 2);
    return rtfx_join(rtfx_join(rtfx_join("- 2026-11-20 12:", minute), " Teo Lazarov: "), rtfx_join(rtfx_id(at), "\n"));
}

static void t_the_newest_twenty_comments_are_shown_and_the_rest_named(ctest_t *test) {
    uint32_t at;
    CHECK(test, opened());
    CHECK(test, rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, START, "Chatty request", NULL) == 1);
    comments(25);
    rtfx_expect_begin("Comments 6-25 of 25, oldest first:\n");
    for (at = 6; at <= 25; at++) rtfx_expect_add(comment_line(at));
    rtfx_expect_add("5 earlier comments not shown; call get_request with comments_from 5 to see them.\n");
    CHECK(test, strstr(shown(1), rtfx_expected()) != NULL);
    rtfx_expect_begin("History (1):\n- 2026-11-20 12:00 Mira Dobreva: created as idea\n");
    rtfx_expect_add("Comments 1-5 of 25, oldest first:\n");
    for (at = 1; at <= 5; at++) rtfx_expect_add(comment_line(at));
    CHECK(test, strstr(shown_from(1, "5"), rtfx_expected()) != NULL);
}

static void t_comments_from_counts_back_from_the_given_comment(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, START, "Chatty request", NULL) == 1);
    comments(25);
    CHECK(test, strstr(shown_from(1, "21"), "Comments 2-21 of 25, oldest first:\n") != NULL);
    CHECK(test, strstr(rtfx_text(), "\n1 earlier comment not shown; call get_request with comments_from 1 to see "
                                    "it.\n") != NULL);
    CHECK(test, strstr(shown_from(1, "1"), "Comments 1-1 of 25, oldest first:\n- 2026-11-20 12:01 Teo Lazarov: R-1\n")
                    != NULL);
    CHECK_EQ_STR(test, shown_from(1, "26"), "comments_from must be an integer from 1 to 25\n");
    CHECK(test, rtfx_is_error());
    CHECK_EQ_STR(test, shown_from(1, "0"), "comments_from must be an integer from 1 to 25\n");
}

static void t_comments_from_on_a_request_without_comments_accepts_only_one(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, START, "Quiet request", NULL) == 1);
    CHECK(test, strstr(shown_from(1, "1"), "Comments: none\n") != NULL);
    CHECK_EQ_STR(test, shown_from(1, "2"), "comments_from must be an integer from 1 to 1\n");
}

static void t_a_request_whose_text_never_arrived_is_marked_incomplete(ctest_t *test) {
    requests_open_t open;
    CHECK(test, opened());
    memset(&open, 0, sizeof open);
    open.at = RTFX_NOW - RTFX_HOUR;
    open.author = RTFX_MIRA;
    open.title_len = 5;
    open.body_len = 10;
    open.kind = REQUESTS_FEATURE;
    CHECK(test, rtfx_command(REQUESTS_OPEN, &open, sizeof open));
    CHECK_EQ_STR(test, shown(1),
                 "R-1 feature: (title not fully received)\n"
                 "Status: idea since 2026-11-29 11:00, set by Mira Dobreva\n"
                 "Author: Mira Dobreva, created 2026-11-29 11:00\n"
                 "INCOMPLETE: the title and the body were not fully received; the author can send them again with "
                 "edit_request.\n"
                 "Body: not fully received\n"
                 "History (1):\n"
                 "- 2026-11-29 11:00 Mira Dobreva: created as idea\n"
                 "Comments: none\n");
}

static void t_a_missing_title_alone_is_named_alone(ctest_t *test) {
    requests_open_t open;
    CHECK(test, opened());
    memset(&open, 0, sizeof open);
    open.at = RTFX_NOW - RTFX_HOUR;
    open.author = RTFX_TEO;
    open.title_len = 5;
    open.kind = REQUESTS_BUG;
    CHECK(test, rtfx_command(REQUESTS_OPEN, &open, sizeof open));
    CHECK(test, strstr(shown(1), "INCOMPLETE: the title was not fully received; the author can send it again with "
                                 "edit_request.\nBody: none\n") != NULL);
}

static void t_a_missing_body_alone_is_named_alone_and_never_shown_as_empty(ctest_t *test) {
    CHECK(test, opened());
    rtfx_fail_submit(3);
    CHECK(test, rtfx_new_request(REQTOOL_REPORT_BUG, RTFX_TEO, RTFX_NOW, "Lights stay on", "All night long.") == 0);
    CHECK_EQ_STR(test, shown(1),
                 "R-1 bug: Lights stay on\n"
                 "Status: reported since 2026-11-29 12:00, set by Teo Lazarov\n"
                 "Author: Teo Lazarov, created 2026-11-29 12:00\n"
                 "INCOMPLETE: the body was not fully received; the author can send it again with edit_request.\n"
                 "Body: not fully received\n"
                 "History (1):\n"
                 "- 2026-11-29 12:00 Teo Lazarov: created as reported\n"
                 "Comments: none\n");
}

static void t_an_incomplete_comment_is_shown_as_not_received(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, rtfx_new_request(REQTOOL_REPORT_BUG, RTFX_TEO, START, "Lights stay on", NULL) == 1);
    rtfx_fail_submit(2);
    CHECK(test, !rtfx_comment(RTFX_MIRA, START + RTFX_HOUR, 1, "Also in the hall."));
    CHECK(test, strstr(shown(1), "Comments 1-1 of 1, oldest first:\n- 2026-11-20 13:00 Mira Dobreva: (comment text "
                                 "not fully received)\n") != NULL);
}

static void t_sending_the_text_again_completes_the_request(ctest_t *test) {
    CHECK(test, opened());
    rtfx_fail_submit(2);
    CHECK(test, rtfx_new_request(REQTOOL_REPORT_BUG, RTFX_TEO, START, "Lights stay on", "All night long.") == 0);
    rtfx_as(RTFX_TEO, START + RTFX_HOUR);
    CHECK(test, rtfx_call(REQTOOL_EDIT_REQUEST, "{\"id\":\"R-1\",\"title\":\"Lights stay on\",\"body\":\"All night "
                                                "long.\"}"));
    CHECK(test, !rtfx_is_error());
    CHECK_EQ_STR(test, shown(1),
                 "R-1 bug: Lights stay on\n"
                 "Status: reported since 2026-11-20 12:00, set by Teo Lazarov\n"
                 "Author: Teo Lazarov, created 2026-11-20 12:00, last edited 2026-11-20 13:00\n"
                 "Body:\n"
                 "  All night long.\n"
                 "History (2):\n"
                 "- 2026-11-20 12:00 Teo Lazarov: created as reported\n"
                 "- 2026-11-20 13:00 Teo Lazarov: edited the title and the body\n"
                 "Comments: none\n");
}

static void t_times_follow_summer_time(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, SUMMER_MORNING_UTC, "Terrace seating", NULL) == 1);
    CHECK(test, strstr(shown(1), "Author: Mira Dobreva, created 2026-07-01 12:30\n") != NULL);
}

static const char *longest_comment(void) {
    return rtfx_join(rtfx_repeat("b\n", REQUESTS_COMMENT_MAX / 2 - 1), "zz");
}

static void worst_case(void) {
    uint32_t wide = rtfx_add_person(rtfx_repeat("Ж", PEOPLE_NAME_BYTES / 2), "w@x"), at;
    rtfx_new_request(REQTOOL_REQUEST_FEATURE, wide, START, rtfx_repeat("ж", REQUESTS_TITLE_MAX / 2),
                     rtfx_join(rtfx_repeat("a\n", REQUESTS_BODY_MAX / 2 - 1), "zz"));
    for (at = 0; at < 24; at++) {
        rtfx_move(wide, START + at, 1, at % 2 == 0 ? "in_progress" : "implemented",
                  rtfx_repeat("n", REQUESTS_NOTE_MAX));
    }
    for (at = 0; at < 30; at++) rtfx_comment(wide, START + at, 1, longest_comment());
}

static size_t earlier_named(const char *text) {
    const char *mark = strstr(text, "with comments_from ");
    size_t value = 0;
    if (mark == NULL) return 0;
    for (mark += strlen("with comments_from "); *mark >= '0' && *mark <= '9'; mark++) {
        value = value * 10 + (size_t)(*mark - '0');
    }
    return value;
}

static void t_the_largest_request_fits_the_text_budget_and_names_the_rest(ctest_t *test) {
    size_t earlier, pages = 0;
    CHECK(test, opened());
    worst_case();
    CHECK_EQ_U64(test, rtfx_ctx()->comments->n_comments, 30);
    CHECK_EQ_U64(test, rtfx_ctx()->history->n_changes, 24);
    shown(1);
    earlier = earlier_named(rtfx_text());
    CHECK(test, rtfx_text_len() <= RTFX_TEXT_BUDGET);
    CHECK(test, earlier > 0 && earlier < 30);
    CHECK(test, strstr(rtfx_text(), " to see them.\n") != NULL);
    while (earlier > 0 && pages < 30) {
        shown_from(1, rtfx_id((uint32_t)earlier) + 2);
        CHECK(test, rtfx_text_len() <= RTFX_TEXT_BUDGET);
        CHECK(test, !rtfx_is_error());
        earlier = earlier_named(rtfx_text());
        pages++;
    }
    CHECK_EQ_U64(test, earlier, 0);
    CHECK(test, strstr(rtfx_text(), "Comments 1-") != NULL);
}

CTEST_SUITE("reqtool_get",
            {"a_feature_from_idea_to_implemented_shows_its_whole_history",
             t_a_feature_from_idea_to_implemented_shows_its_whole_history},
            {"a_bug_from_reported_to_fixed_speaks_the_words_of_a_bug",
             t_a_bug_from_reported_to_fixed_speaks_the_words_of_a_bug},
            {"a_duplicate_shows_the_status_of_its_original", t_a_duplicate_shows_the_status_of_its_original},
            {"the_history_shows_the_creation_and_the_latest_twenty_changes",
             t_the_history_shows_the_creation_and_the_latest_twenty_changes},
            {"the_newest_twenty_comments_are_shown_and_the_rest_named",
             t_the_newest_twenty_comments_are_shown_and_the_rest_named},
            {"comments_from_counts_back_from_the_given_comment", t_comments_from_counts_back_from_the_given_comment},
            {"comments_from_on_a_request_without_comments_accepts_only_one",
             t_comments_from_on_a_request_without_comments_accepts_only_one},
            {"a_request_whose_text_never_arrived_is_marked_incomplete",
             t_a_request_whose_text_never_arrived_is_marked_incomplete},
            {"a_missing_title_alone_is_named_alone", t_a_missing_title_alone_is_named_alone},
            {"a_missing_body_alone_is_named_alone_and_never_shown_as_empty",
             t_a_missing_body_alone_is_named_alone_and_never_shown_as_empty},
            {"an_incomplete_comment_is_shown_as_not_received", t_an_incomplete_comment_is_shown_as_not_received},
            {"sending_the_text_again_completes_the_request", t_sending_the_text_again_completes_the_request},
            {"times_follow_summer_time", t_times_follow_summer_time},
            {"the_largest_request_fits_the_text_budget_and_names_the_rest",
             t_the_largest_request_fits_the_text_budget_and_names_the_rest})
