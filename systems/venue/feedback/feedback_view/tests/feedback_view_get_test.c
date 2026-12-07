#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

enum { MINUTE = VB_MINUTE, HOUR = VB_HOUR, DAY = VB_DAY, START = VB_NOW - 9 * VB_DAY };

static const char *shown(uint32_t request) {
    feedback_answered answered = view_bench_get(request, 0);
    return view_bench_show(&answered) ? feedback_view_bench_text() : "(no reply)";
}

static bool move(uint32_t person, int64_t when, uint8_t status, const char *note) {
    view_bench_move change = {.person = person, .request = 1, .status = status, .when = when, .note = note};
    return view_bench_move_to(&change);
}

static bool edit_body(int64_t when, const char *body) {
    view_bench_edit change = {.person = VB_MIRA, .request = 1, .edits = FEEDBACK_EDITS_BODY, .when = when, .body = body};
    return view_bench_edit_to(&change);
}

static bool feature_story(void) {
    view_bench_new request = {.author = VB_MIRA, .kind = FEEDBACK_KIND_FEATURE, .when = START + 6 * HOUR + 2 * MINUTE,
                              .title = "Export sales by weekday",
                              .body = "I would like to see the sales of each weekday for the last three months,\nto plan the bar staff."};
    return view_bench_standard() && feedback_view_bench_request(&request) == 1 &&
           edit_body(START + DAY - 2 * HOUR,
                     "I would like to see the sales of each weekday\nfor the last three months, to plan the bar staff.") &&
           move(VB_TEO, START + 2 * DAY, FEEDBACK_STATUS_ACCEPTED, "good idea") &&
           view_bench_comment(VB_TEO, 1, START + 3 * DAY + HOUR, "Per night or per calendar day?") &&
           view_bench_comment(VB_MIRA, 1, START + 3 * DAY + 5 * HOUR / 2, "Per night.\nThe night starts at noon.") &&
           move(VB_TEO, START + 7 * DAY - 50 * MINUTE, FEEDBACK_STATUS_PLANNED, NULL) &&
           move(VB_DARA, START + 8 * DAY, FEEDBACK_STATUS_IN_PROGRESS, NULL) &&
           move(VB_TEO, VB_NOW - HOUR, FEEDBACK_STATUS_DONE, "done in the December release");
}

static void t_a_feature_from_idea_to_implemented_shows_its_whole_history(ctest_t *test) {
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
                 "- 2026-11-28 12:00 \xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0: planned -> in_progress\n"
                 "- 2026-11-29 11:00 Teo Lazarov: in_progress -> implemented; note: done in the December release\n"
                 "Comments 1-2 of 2, oldest first:\n"
                 "- 2026-11-23 13:00 Teo Lazarov: Per night or per calendar day?\n"
                 "- 2026-11-23 14:30 Mira Dobreva: Per night.\n"
                 "  The night starts at noon.\n");
}

static bool bug_story(void) {
    view_bench_new request = {.author = VB_TEO, .kind = FEEDBACK_KIND_BUG, .when = START, .title = "Card reader beeps twice",
                              .body = "Pay by card at the bar.\nThe reader beeps twice and shows nothing."};
    return view_bench_standard() && feedback_view_bench_request(&request) == 1 &&
           move(VB_MIRA, START + HOUR, FEEDBACK_STATUS_ACCEPTED, NULL) &&
           view_bench_comment(VB_DARA, 1, START + 2 * HOUR, "Same at the door.") &&
           move(VB_MIRA, START + DAY, FEEDBACK_STATUS_IN_PROGRESS, "cable swapped") &&
           move(VB_TEO, START + 2 * DAY, FEEDBACK_STATUS_DONE, NULL);
}

static void t_a_bug_from_reported_to_fixed_speaks_the_words_of_a_bug(ctest_t *test) {
    feedback_answered moved = feedback_view_bench_answered(FEEDBACK_TOOL_SET_REQUEST_STATUS, FEEDBACK_OUTCOME_CHANGED, 1);
    CHECK(test, bug_story());
    view_bench_now(START + 2 * DAY);
    CHECK(test, view_bench_says(&moved,
                                "Status of R-1: in_progress -> fixed.\n"
                                "R-1 bug fixed since 2026-11-22 (was in_progress) NEW MOVED: Card reader beeps twice | by Teo "
                                "Lazarov on 2026-11-20 | 1 comment, last 2026-11-20\n"));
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
                 "- 2026-11-20 14:00 \xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0: Same at the door.\n");
}

static void t_a_duplicate_shows_the_status_of_its_original(ctest_t *test) {
    view_bench_move planned = {.person = VB_TEO, .request = 1, .status = FEEDBACK_STATUS_PLANNED, .when = START + DAY};
    view_bench_move copy = {.person = VB_TEO, .request = 2, .status = FEEDBACK_STATUS_DUPLICATE, .duplicate_of = 1,
                            .when = START + 2 * DAY};
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, START, "Export sales by weekday"), 1);
    CHECK_EQ_U64(test, view_bench_feature(VB_DARA, START + HOUR, "Sales per weekday"), 2);
    CHECK(test, view_bench_move_to(&planned) && view_bench_move_to(&copy));
    CHECK_EQ_STR(test, shown(2),
                 "R-2 feature: Sales per weekday\n"
                 "Status: duplicate of R-1 (now planned) since 2026-11-22 12:00, set by Teo Lazarov\n"
                 "Author: \xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0, created 2026-11-20 13:00\n"
                 "Body: none\n"
                 "History (2):\n"
                 "- 2026-11-20 13:00 \xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0: created as idea\n"
                 "- 2026-11-22 12:00 Teo Lazarov: idea -> duplicate of R-1\n"
                 "Comments: none\n");
}

static void t_the_history_shows_the_creation_and_the_latest_twenty_changes(ctest_t *test) {
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, START, "Swinging statuses"), 1);
    for (int64_t step = 1; step <= 22; step++) {
        CHECK(test, move(VB_TEO, START + step * MINUTE, step % 2 == 1 ? FEEDBACK_STATUS_PLANNED : FEEDBACK_STATUS_ACCEPTED, NULL));
    }
    (void)shown(1);
    CHECK(test, feedback_view_bench_has("History (23):\n- 2026-11-20 12:00 Mira Dobreva: created as idea\n- (2 earlier changes not shown)\n"
                               "- 2026-11-20 12:03 Teo Lazarov: accepted -> planned\n"));
    CHECK(test, feedback_view_bench_has("- 2026-11-20 12:22 Teo Lazarov: planned -> accepted\nComments: none\n"));
    CHECK(test, !feedback_view_bench_has("12:02 Teo"));
}

static void comments(uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        (void)view_bench_comment(VB_TEO, 1, START + number * MINUTE, view_bench_id(number));
    }
}

static const char *comment_line(uint32_t number) {
    const char *minute = view_bench_join(number < 10 ? "0" : "", view_bench_id(number) + 2);
    return view_bench_join(view_bench_join(view_bench_join("- 2026-11-20 12:", minute), " Teo Lazarov: "),
                           view_bench_join(view_bench_id(number), "\n"));
}

static const char *shown_from(uint32_t request, uint32_t from) {
    feedback_answered answered = view_bench_get(request, from);
    return view_bench_show(&answered) ? feedback_view_bench_text() : "(no reply)";
}

static void t_the_newest_twenty_comments_are_shown_and_the_rest_named(ctest_t *test) {
    static char expected[4096];
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, START, "Chatty request"), 1);
    comments(25);
    strcpy(expected, "Comments 6-25 of 25, oldest first:\n");
    for (uint32_t number = 6; number <= 25; number++) strcat(expected, comment_line(number));
    strcat(expected, "5 earlier comments not shown; call get_request with comments_from 5 to see them.\n");
    CHECK(test, strstr(shown(1), expected) != NULL);
    strcpy(expected, "History (1):\n- 2026-11-20 12:00 Mira Dobreva: created as idea\nComments 1-5 of 25, oldest first:\n");
    for (uint32_t number = 1; number <= 5; number++) strcat(expected, comment_line(number));
    CHECK(test, strstr(shown_from(1, 5), expected) != NULL);
}

static void t_comments_from_counts_back_from_the_given_comment(ctest_t *test) {
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, START, "Chatty request"), 1);
    comments(25);
    CHECK(test, strstr(shown_from(1, 21), "Comments 2-21 of 25, oldest first:\n") != NULL);
    CHECK(test, feedback_view_bench_has("\n1 earlier comment not shown; call get_request with comments_from 1 to see it.\n"));
    CHECK(test, strstr(shown_from(1, 1), "Comments 1-1 of 25, oldest first:\n- 2026-11-20 12:01 Teo Lazarov: R-1\n") != NULL);
    CHECK_EQ_STR(test, shown_from(1, 26), "comments_from must be an integer from 1 to 25\n");
}

static void t_comments_from_on_a_request_without_comments_accepts_only_one(ctest_t *test) {
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, START, "Quiet request"), 1);
    CHECK(test, strstr(shown_from(1, 1), "Comments: none\n") != NULL);
    CHECK_EQ_STR(test, shown_from(1, 2), "comments_from must be an integer from 1 to 1\n");
}

static void t_a_request_whose_text_never_arrived_is_marked_incomplete(ctest_t *test) {
    view_bench_new request = {.author = VB_MIRA, .kind = FEEDBACK_KIND_FEATURE, .missing = FEEDBACK_MISSING_ALL, .when = VB_NOW - HOUR};
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, feedback_view_bench_request(&request), 1);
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
    view_bench_new request = {.author = VB_TEO, .kind = FEEDBACK_KIND_BUG, .missing = FEEDBACK_MISSING_TITLE, .when = VB_NOW - HOUR};
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, feedback_view_bench_request(&request), 1);
    CHECK(test, strstr(shown(1), "INCOMPLETE: the title was not fully received; the author can send it again with "
                                 "edit_request.\nBody: none\n") != NULL);
}

static void t_a_missing_body_alone_is_named_alone_and_never_shown_as_empty(ctest_t *test) {
    view_bench_new request = {.author = VB_TEO, .kind = FEEDBACK_KIND_BUG, .missing = FEEDBACK_MISSING_BODY, .when = VB_NOW,
                              .title = "Lights stay on"};
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, feedback_view_bench_request(&request), 1);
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
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_bug(VB_TEO, START, "Lights stay on"), 1);
    CHECK(test, view_bench_partial_comment(VB_MIRA, 1, START + HOUR, ""));
    CHECK(test, strstr(shown(1), "Comments 1-1 of 1, oldest first:\n- 2026-11-20 13:00 Mira Dobreva: (comment text "
                                 "not fully received)\n") != NULL);
}

static void t_sending_the_text_again_completes_the_request(ctest_t *test) {
    view_bench_new request = {.author = VB_TEO, .kind = FEEDBACK_KIND_BUG, .missing = FEEDBACK_MISSING_ALL, .when = START};
    view_bench_edit again = {.person = VB_TEO, .request = 1, .edits = FEEDBACK_EDITS_ALL, .when = START + HOUR,
                             .title = "Lights stay on", .body = "All night long."};
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, feedback_view_bench_request(&request), 1);
    CHECK(test, view_bench_edit_to(&again));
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
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, view_bench_feature(VB_MIRA, 1782898200, "Terrace seating"), 1);
    CHECK(test, strstr(shown(1), "Author: Mira Dobreva, created 2026-07-01 12:30\n") != NULL);
}

CTEST_SUITE("feedback_view_get",
            {"a_feature_from_idea_to_implemented_shows_its_whole_history",
             t_a_feature_from_idea_to_implemented_shows_its_whole_history},
            {"a_bug_from_reported_to_fixed_speaks_the_words_of_a_bug", t_a_bug_from_reported_to_fixed_speaks_the_words_of_a_bug},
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
            {"times_follow_summer_time", t_times_follow_summer_time})
