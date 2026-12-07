#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

enum { START = VB_NOW - 2 * VB_DAY };

static const char export_head[] = "R-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on ";

static bool one_request(void) {
    view_bench_new request = {.author = VB_MIRA, .kind = FEEDBACK_KIND_FEATURE, .when = START,
                              .title = "Export sales by weekday", .body = "Per weekday."};
    return view_bench_standard() && feedback_view_bench_request(&request) == 1;
}

static feedback_answered commented(void) {
    return feedback_view_bench_answered(FEEDBACK_TOOL_COMMENT_ON_REQUEST, FEEDBACK_OUTCOME_CHANGED, 1);
}

static feedback_answered edited(void) {
    return feedback_view_bench_answered(FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_OUTCOME_CHANGED, 1);
}

static void t_a_comment_is_added_and_answered_with_the_line(ctest_t *test) {
    feedback_answered answered = commented();
    CHECK(test, one_request());
    CHECK(test, view_bench_comment(VB_TEO, 1, VB_NOW, "Per night or per calendar day?"));
    CHECK(test, view_bench_says(&answered, view_bench_join(view_bench_join("Comment added to R-1.\n", export_head),
                                                           "2026-11-27 | 1 comment, last 2026-11-29\n")));
}

static void t_a_cyrillic_comment_with_lines_and_tabs_round_trips(ctest_t *test) {
    feedback_answered answered = view_bench_get(1, 0);
    CHECK(test, one_request());
    CHECK(test, view_bench_comment(VB_DARA, 1, VB_NOW,
                                   "\xD0\x92\xD0\xB8\xD0\xB4\xD1\x8F\xD1\x85 \xD0\xB3\xD0\xBE.\n\t\xD0\x92\xD1\x80\n\xD1\x81\xD0\xBB\xD0\xB5\xD0\xB4"));
    CHECK(test, view_bench_show(&answered));
    CHECK(test, feedback_view_bench_has("- 2026-11-29 12:00 \xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0: "
                               "\xD0\x92\xD0\xB8\xD0\xB4\xD1\x8F\xD1\x85 \xD0\xB3\xD0\xBE.\n  \t\xD0\x92\xD1\x80\n  \xD1\x81\xD0\xBB\xD0\xB5\xD0\xB4\n"));
}

static void t_anyone_may_comment_on_a_finished_or_withdrawn_request(ctest_t *test) {
    view_bench_move declined = {.person = VB_TEO, .request = 1, .status = FEEDBACK_STATUS_DECLINED, .when = START + VB_HOUR};
    view_bench_move idea = {.person = VB_MIRA, .request = 1, .status = FEEDBACK_STATUS_NEW, .when = START + 3 * VB_HOUR};
    view_bench_move withdrawn = {.person = VB_MIRA, .request = 1, .status = FEEDBACK_STATUS_WITHDRAWN, .when = START + 4 * VB_HOUR};
    feedback_answered answered = commented();
    CHECK(test, one_request());
    CHECK(test, view_bench_move_to(&declined) && view_bench_comment(VB_DARA, 1, START + 2 * VB_HOUR, "Pity."));
    CHECK(test, view_bench_move_to(&idea) && view_bench_move_to(&withdrawn));
    CHECK(test, view_bench_comment(VB_TEO, 1, START + 5 * VB_HOUR, "Noted."));
    CHECK(test, view_bench_says(&answered,
                                "Comment added to R-1.\nR-1 feature withdrawn since 2026-11-27 (was idea) NEW MOVED: Export sales by "
                                "weekday | by Mira Dobreva on 2026-11-27 | 2 comments, last 2026-11-27\n"));
}

static void t_a_failed_comment_part_answers_not_fully_stored(ctest_t *test) {
    feedback_answered answered = commented();
    CHECK(test, one_request());
    CHECK(test, view_bench_partial_comment(VB_TEO, 1, VB_NOW, ""));
    answered.missing = 1;
    CHECK(test, view_bench_fails(&answered,
                                 "Comment added to R-1, but its text was not fully stored; add it again with comment_on_request.\n"
                                 "R-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | 1 "
                                 "comment, last 2026-11-29\n"));
}

static void t_a_failed_comment_record_changes_nothing(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, 0, 0);
    CHECK(test, one_request());
    CHECK(test, view_bench_fails(&answered, "the server could not store the change; nothing was changed\n"));
}

static void t_no_room_for_comments_is_refused_with_the_line(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST, FEEDBACK_REJECT_COMMENTS_FULL, 1);
    CHECK(test, one_request());
    view_bench_book_mut()->request[0].n_comments = FEEDBACK_COMMENTS_CAP;
    view_bench_book_mut()->request[0].commented_utc = START;
    CHECK(test, view_bench_direct_says(&answered,
                                       "Refused: there is no room for more comments (4096 in all); the comment was not added. Tell the "
                                       "operator.\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on "
                                       "2026-11-27 | 4096 comments, last 2026-11-27\n",
                                       true));
}

static void t_the_author_edits_the_title(ctest_t *test) {
    view_bench_edit change = {.person = VB_MIRA, .request = 1, .edits = FEEDBACK_EDITS_TITLE, .when = VB_NOW,
                              .title = "Export sales by weekday and by month"};
    feedback_answered answered = edited();
    CHECK(test, one_request() && view_bench_edit_to(&change));
    CHECK(test, view_bench_says(&answered,
                                "Edited R-1 (the title).\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday and by month "
                                "| by Mira Dobreva on 2026-11-27 | no comments\n"));
}

static void t_editing_both_names_the_title_and_the_body(ctest_t *test) {
    view_bench_edit change = {.person = VB_MIRA, .request = 1, .edits = FEEDBACK_EDITS_ALL, .when = VB_NOW,
                              .title = "Export sales", .body = "wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww"};
    feedback_answered answered = edited();
    CHECK(test, one_request() && view_bench_edit_to(&change));
    CHECK(test, view_bench_says(&answered,
                                "Edited R-1 (the title and the body).\nR-1 feature idea since 2026-11-27 NEW: Export sales | by Mira "
                                "Dobreva on 2026-11-27 | no comments\n"));
}

static void t_an_empty_body_removes_the_body(ctest_t *test) {
    view_bench_edit change = {.person = VB_MIRA, .request = 1, .edits = FEEDBACK_EDITS_BODY, .when = VB_NOW};
    feedback_answered answered = edited();
    feedback_answered get = view_bench_get(1, 0);
    CHECK(test, one_request() && view_bench_edit_to(&change));
    CHECK(test, view_bench_says(&answered, view_bench_join(view_bench_join("Edited R-1 (the body).\n", export_head),
                                                           "2026-11-27 | no comments\n")));
    CHECK(test, view_bench_show(&get));
    CHECK(test, feedback_view_bench_has("\nBody: none\n"));
    CHECK(test, feedback_view_bench_has("- 2026-11-29 12:00 Mira Dobreva: edited the body\n"));
}

static void t_an_edit_changes_neither_status_nor_order(ctest_t *test) {
    view_bench_edit change = {.person = VB_MIRA, .request = 1, .edits = FEEDBACK_EDITS_TITLE, .when = VB_NOW,
                              .title = "Export sales by month"};
    feedback_answered list = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    CHECK(test, one_request());
    CHECK_EQ_U64(test, view_bench_bug(VB_TEO, START + VB_HOUR, "Lights stay on"), 2);
    CHECK(test, view_bench_edit_to(&change));
    CHECK(test, view_bench_says(&list,
                                "2 requests match status=any kind=any author=anyone; showing 1-2, latest status change first.\n"
                                "R-2 bug reported since 2026-11-27 NEW: Lights stay on | by Teo Lazarov on 2026-11-27 | no comments\n"
                                "R-1 feature idea since 2026-11-27 NEW: Export sales by month | by Mira Dobreva on 2026-11-27 | no "
                                "comments\n"));
}

static void t_someone_else_cannot_edit_and_is_told_to_comment(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_REJECT_NOT_AUTHOR, 1);
    CHECK(test, one_request());
    CHECK(test, view_bench_fails(&answered, view_bench_join(
        "Refused: only the author of R-1, Mira Dobreva, can edit or withdraw it; you can comment on it instead.\n",
        view_bench_join(export_head, "2026-11-27 | no comments\n"))));
}

static void t_a_finished_request_cannot_be_edited(ctest_t *test) {
    view_bench_move done = {.person = VB_TEO, .request = 1, .status = FEEDBACK_STATUS_DONE, .when = START + VB_HOUR};
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_REJECT_CLOSED, 1);
    CHECK(test, one_request() && view_bench_move_to(&done));
    CHECK(test, view_bench_fails(&answered,
                                 "Refused: R-1 is implemented; it can be edited or withdrawn only while it is open.\nR-1 feature "
                                 "implemented since 2026-11-27 (was idea) NEW MOVED: Export sales by weekday | by Mira Dobreva on "
                                 "2026-11-27 | no comments\n"));
}

static void t_a_withdrawn_request_cannot_be_edited(ctest_t *test) {
    view_bench_move gone = {.person = VB_MIRA, .request = 1, .status = FEEDBACK_STATUS_WITHDRAWN, .when = START + VB_HOUR};
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_REJECT_CLOSED, 1);
    CHECK(test, one_request() && view_bench_move_to(&gone));
    CHECK(test, view_bench_show(&answered));
    CHECK(test, feedback_view_bench_starts("Refused: R-1 is withdrawn; it can be edited or withdrawn only while it is open.\n"));
}

static void t_a_failed_edit_part_answers_not_fully_stored(ctest_t *test) {
    view_bench_edit change = {.person = VB_MIRA, .request = 1, .edits = FEEDBACK_EDITS_TITLE,
                              .missing = FEEDBACK_MISSING_TITLE, .when = VB_NOW};
    feedback_answered answered = edited();
    CHECK(test, one_request() && view_bench_edit_to(&change));
    answered.missing = FEEDBACK_MISSING_TITLE;
    CHECK(test, view_bench_fails(&answered,
                                 "Edited R-1, but the new text was not fully stored; call edit_request again with the same text.\n"
                                 "R-1 feature idea since 2026-11-27 NEW INCOMPLETE: (title not fully received) | by Mira Dobreva on "
                                 "2026-11-27 | no comments\n"));
}

static void t_a_full_history_refuses_edits_but_not_comments(ctest_t *test) {
    view_bench_move planned = {.person = VB_TEO, .request = 1, .status = FEEDBACK_STATUS_PLANNED, .when = START + VB_HOUR};
    view_bench_move back = {.person = VB_TEO, .request = 1, .status = FEEDBACK_STATUS_NEW, .when = START + VB_HOUR};
    feedback_answered answered = feedback_view_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_REJECT_CHANGES_FULL, 1);
    CHECK(test, one_request() && view_bench_move_to(&planned) && view_bench_move_to(&back));
    CHECK(test, view_bench_fails(&answered,
                                 "Refused: there is no room for more status changes and edits (4096 in all); nothing was changed. Tell "
                                 "the operator.\nR-1 feature idea since 2026-11-27 (was planned) NEW MOVED: Export sales by weekday | "
                                 "by Mira Dobreva on 2026-11-27 | no comments\n"));
    CHECK(test, view_bench_comment(VB_TEO, 1, VB_NOW, "Still here."));
    answered = commented();
    CHECK(test, view_bench_show(&answered));
    CHECK(test, feedback_view_bench_starts("Comment added to R-1.\n"));
}

CTEST_SUITE("feedback_view_write",
            {"a_comment_is_added_and_answered_with_the_line", t_a_comment_is_added_and_answered_with_the_line},
            {"a_cyrillic_comment_with_lines_and_tabs_round_trips", t_a_cyrillic_comment_with_lines_and_tabs_round_trips},
            {"anyone_may_comment_on_a_finished_or_withdrawn_request", t_anyone_may_comment_on_a_finished_or_withdrawn_request},
            {"a_failed_comment_part_answers_not_fully_stored", t_a_failed_comment_part_answers_not_fully_stored},
            {"a_failed_comment_record_changes_nothing", t_a_failed_comment_record_changes_nothing},
            {"no_room_for_comments_is_refused_with_the_line", t_no_room_for_comments_is_refused_with_the_line},
            {"the_author_edits_the_title", t_the_author_edits_the_title},
            {"editing_both_names_the_title_and_the_body", t_editing_both_names_the_title_and_the_body},
            {"an_empty_body_removes_the_body", t_an_empty_body_removes_the_body},
            {"an_edit_changes_neither_status_nor_order", t_an_edit_changes_neither_status_nor_order},
            {"someone_else_cannot_edit_and_is_told_to_comment", t_someone_else_cannot_edit_and_is_told_to_comment},
            {"a_finished_request_cannot_be_edited", t_a_finished_request_cannot_be_edited},
            {"a_withdrawn_request_cannot_be_edited", t_a_withdrawn_request_cannot_be_edited},
            {"a_failed_edit_part_answers_not_fully_stored", t_a_failed_edit_part_answers_not_fully_stored},
            {"a_full_history_refuses_edits_but_not_comments", t_a_full_history_refuses_edits_but_not_comments})
