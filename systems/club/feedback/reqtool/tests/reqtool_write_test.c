#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/reqtool/tests/rtfx.h"

enum { MINUTE = 60, START = RTFX_NOW - 2 * RTFX_DAY };

static const char export_line_head[] =
    "R-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on ";

static bool opened_with_one_request(void) {
    return rtfx_open() && rtfx_people() &&
           rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, START, "Export sales by weekday", "Per weekday.") == 1;
}

static void comment_text(uint32_t person, const char *text, size_t len) {
    rtfx_as(person, RTFX_NOW);
    rtfx_args_begin();
    rtfx_args_str("id", "R-1");
    rtfx_args_text("text", text, len);
    rtfx_call(REQTOOL_COMMENT_ON_REQUEST, rtfx_args_end());
}

static void edit(uint32_t person, const char *title, const char *body) {
    rtfx_as(person, RTFX_NOW);
    rtfx_args_begin();
    rtfx_args_str("id", "R-1");
    if (title != NULL) rtfx_args_str("title", title);
    if (body != NULL) rtfx_args_str("body", body);
    rtfx_call(REQTOOL_EDIT_REQUEST, rtfx_args_end());
}

static void t_a_comment_is_added_and_answered_with_the_line(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    rtfx_mark();
    comment_text(RTFX_TEO, "Per night or per calendar day?", 30);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Comment added to R-1.\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira "
                 "Dobreva on 2026-11-27 | 1 comment, last 2026-11-29\n");
    CHECK(test, !rtfx_is_error());
    CHECK_EQ_U64(test, rtfx_new_facts(), 2);
    CHECK_EQ_U64(test, rtfx_new_fact_type(0), REQUESTS_COMMENTED);
    CHECK_EQ_U64(test, rtfx_new_fact_type(1), REQUESTS_COMMENT_PART);
}

static void t_a_comment_of_exactly_the_limit_is_accepted_and_one_more_byte_is_not(ctest_t *test) {
    const requests_comment_entry_t *stored = NULL;
    CHECK(test, opened_with_one_request());
    comment_text(RTFX_TEO, rtfx_repeat("c", REQUESTS_COMMENT_MAX), REQUESTS_COMMENT_MAX);
    CHECK(test, !rtfx_is_error());
    CHECK_EQ_U64(test, requests_comments_of(rtfx_ctx()->comments, 1, 0, &stored, 1, NULL), 1);
    CHECK_EQ_U64(test, requests_comment_text(stored).len, REQUESTS_COMMENT_MAX);
    comment_text(RTFX_TEO, rtfx_repeat("c", REQUESTS_COMMENT_MAX + 1), REQUESTS_COMMENT_MAX + 1);
    CHECK_EQ_STR(test, rtfx_text(),
                 "text is too long: 1025 bytes, the limit is 1024 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 bytes\n");
    CHECK(test, rtfx_is_error());
}

static void t_a_cyrillic_comment_with_lines_and_tabs_round_trips(ctest_t *test) {
    const char *said = "Видях го пак.\r\n\tВратата не се отваря\nслед полунощ.";
    const requests_comment_entry_t *stored = NULL;
    CHECK(test, opened_with_one_request());
    comment_text(RTFX_DARA, said, strlen(said));
    CHECK(test, !rtfx_is_error());
    requests_comments_of(rtfx_ctx()->comments, 1, 0, &stored, 1, NULL);
    CHECK(test, core_str_eq(requests_comment_text(stored),
                            core_str_from_cstr("Видях го пак.\n\tВратата не се отваря\nслед полунощ.")));
    rtfx_call_id(REQTOOL_GET_REQUEST, RTFX_MIRA, RTFX_NOW, 1);
    CHECK(test, strstr(rtfx_text(), "- 2026-11-29 12:00 Дара Петкова: Видях го пак.\n  \tВратата не се отваря\n  след "
                                    "полунощ.\n") != NULL);
}

static void t_anyone_may_comment_on_a_finished_or_withdrawn_request(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    CHECK(test, rtfx_move(RTFX_TEO, START + RTFX_HOUR, 1, "declined", NULL));
    CHECK(test, rtfx_comment(RTFX_DARA, START + 2 * RTFX_HOUR, 1, "Pity."));
    CHECK(test, rtfx_move(RTFX_MIRA, START + 3 * RTFX_HOUR, 1, "idea", NULL));
    rtfx_as(RTFX_MIRA, START + 4 * RTFX_HOUR);
    CHECK(test, rtfx_call(REQTOOL_WITHDRAW_REQUEST, "{\"id\":1}"));
    CHECK(test, rtfx_comment(RTFX_TEO, START + 5 * RTFX_HOUR, 1, "Noted."));
    CHECK_EQ_U64(test, requests_get(rtfx_ctx()->requests, 1)->n_comments, 2);
}

static void t_a_failed_comment_part_answers_not_fully_stored(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    rtfx_fail_submit(2);
    comment_text(RTFX_TEO, "Per night?", 10);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Comment added to R-1, but its text was not fully stored; add it again with comment_on_request.\n"
                 "R-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on 2026-11-27 | 1 "
                 "comment, last 2026-11-29\n");
    CHECK(test, rtfx_is_error());
}

static void t_a_failed_comment_record_changes_nothing(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    rtfx_fail_submit(1);
    comment_text(RTFX_TEO, "Per night?", 10);
    CHECK_EQ_STR(test, rtfx_text(), "the server could not store the change; nothing was changed\n");
    CHECK_EQ_U64(test, requests_get(rtfx_ctx()->requests, 1)->n_comments, 0);
}

static void fill_comments(void) {
    requests_comment_t comment;
    uint32_t at;
    memset(&comment, 0, sizeof comment);
    comment.at = START;
    comment.request = 1;
    comment.author = RTFX_TEO;
    comment.len = 1;
    for (at = 0; at < REQUESTS_COMMENTS_CAP; at++) rtfx_command(REQUESTS_COMMENT, &comment, sizeof comment);
}

static void t_no_room_for_comments_is_refused_with_the_line(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    fill_comments();
    comment_text(RTFX_TEO, "One more.", 9);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: there is no room for more comments (4096 in all); the comment was not added. Tell the "
                 "operator.\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on "
                 "2026-11-27 | 4096 comments, last 2026-11-27\n");
    CHECK(test, rtfx_is_error());
}

static void t_the_author_edits_the_title_and_the_log_gets_record_then_parts(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    rtfx_mark();
    edit(RTFX_MIRA, "Export sales by weekday and by month", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Edited R-1 (the title).\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday and by month "
                 "| by Mira Dobreva on 2026-11-27 | no comments\n");
    CHECK_EQ_U64(test, rtfx_new_facts(), 2);
    CHECK_EQ_U64(test, rtfx_new_fact_type(0), REQUESTS_EDITED);
    CHECK_EQ_U64(test, rtfx_new_fact_type(1), REQUESTS_TITLE_PART);
}

static void t_editing_both_sends_the_title_parts_then_the_body_parts(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    rtfx_mark();
    edit(RTFX_MIRA, "Export sales", rtfx_repeat("w", 60));
    CHECK_EQ_STR(test, rtfx_text(),
                 "Edited R-1 (the title and the body).\nR-1 feature idea since 2026-11-27 NEW: Export sales | by Mira "
                 "Dobreva on 2026-11-27 | no comments\n");
    CHECK_EQ_U64(test, rtfx_new_facts(), 4);
    CHECK_EQ_U64(test, rtfx_new_fact_type(0), REQUESTS_EDITED);
    CHECK_EQ_U64(test, rtfx_new_fact_type(1), REQUESTS_TITLE_PART);
    CHECK_EQ_U64(test, rtfx_new_fact_type(2), REQUESTS_BODY_PART);
    CHECK_EQ_U64(test, rtfx_new_fact_type(3), REQUESTS_BODY_PART);
}

static void t_an_empty_body_removes_the_body(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    edit(RTFX_MIRA, NULL, " \r\n ");
    CHECK_EQ_STR(test, rtfx_text(), rtfx_join(rtfx_join("Edited R-1 (the body).\n", export_line_head),
                                              "2026-11-27 | no comments\n"));
    rtfx_call_id(REQTOOL_GET_REQUEST, RTFX_TEO, RTFX_NOW, 1);
    CHECK(test, strstr(rtfx_text(), "\nBody: none\n") != NULL);
    CHECK(test, strstr(rtfx_text(), "- 2026-11-29 12:00 Mira Dobreva: edited the body\n") != NULL);
}

static void t_an_edit_changes_neither_status_nor_order(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    CHECK(test, rtfx_new_request(REQTOOL_REPORT_BUG, RTFX_TEO, START + RTFX_HOUR, "Lights stay on", NULL) == 2);
    edit(RTFX_MIRA, "Export sales by month", NULL);
    rtfx_as(RTFX_DARA, RTFX_NOW);
    rtfx_call(REQTOOL_LIST_REQUESTS, NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "2 requests match status=any kind=any author=anyone; showing 1-2, latest status change first.\n"
                 "R-2 bug reported since 2026-11-27 NEW: Lights stay on | by Teo Lazarov on 2026-11-27 | no comments\n"
                 "R-1 feature idea since 2026-11-27 NEW: Export sales by month | by Mira Dobreva on 2026-11-27 | no "
                 "comments\n");
}

static void t_someone_else_cannot_edit_and_is_told_to_comment(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    rtfx_mark();
    edit(RTFX_TEO, "Hijacked title", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: only the author of R-1, Mira Dobreva, can edit or withdraw it; you can comment on it "
                 "instead.\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on "
                 "2026-11-27 | no comments\n");
    CHECK(test, rtfx_is_error());
    CHECK_EQ_U64(test, rtfx_new_facts(), 1);
    CHECK_EQ_U64(test, rtfx_new_fact_type(0), REQUESTS_REJECTED);
}

static void t_a_finished_request_cannot_be_edited(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    CHECK(test, rtfx_move(RTFX_TEO, START + RTFX_HOUR, 1, "implemented", NULL));
    edit(RTFX_MIRA, "Too late", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: R-1 is implemented; it can be edited or withdrawn only while it is open.\nR-1 feature "
                 "implemented since 2026-11-27 (was idea) NEW MOVED: Export sales by weekday | by Mira Dobreva on "
                 "2026-11-27 | no comments\n");
}

static void t_a_withdrawn_request_cannot_be_edited(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    rtfx_as(RTFX_MIRA, START + RTFX_HOUR);
    CHECK(test, rtfx_call(REQTOOL_WITHDRAW_REQUEST, "{\"id\":\"R-1\"}"));
    edit(RTFX_MIRA, "Too late", NULL);
    CHECK(test, strstr(rtfx_text(), "Refused: R-1 is withdrawn; it can be edited or withdrawn only while it is "
                                    "open.\n") == rtfx_text());
}

static void t_edited_text_at_the_limits(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    edit(RTFX_MIRA, rtfx_repeat("t", REQUESTS_TITLE_MAX), rtfx_repeat("b", REQUESTS_BODY_MAX));
    CHECK(test, !rtfx_is_error());
    CHECK_EQ_U64(test, requests_title(rtfx_ctx()->requests, 1).len, REQUESTS_TITLE_MAX);
    CHECK_EQ_U64(test, requests_body(rtfx_ctx()->bodies, 1).len, REQUESTS_BODY_MAX);
    edit(RTFX_MIRA, rtfx_repeat("t", REQUESTS_TITLE_MAX + 1), NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "title is too long: 161 bytes, the limit is 160 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 bytes\n");
    edit(RTFX_MIRA, NULL, rtfx_repeat("b", REQUESTS_BODY_MAX + 1));
    CHECK_EQ_STR(test, rtfx_text(),
                 "body is too long: 4097 bytes, the limit is 4096 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 bytes\n");
}

static void t_a_failed_edit_part_answers_not_fully_stored(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    rtfx_fail_submit(2);
    edit(RTFX_MIRA, "Export sales by month", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Edited R-1, but the new text was not fully stored; call edit_request again with the same text.\n"
                 "R-1 feature idea since 2026-11-27 NEW INCOMPLETE: (title not fully received) | by Mira Dobreva on "
                 "2026-11-27 | no comments\n");
    CHECK(test, rtfx_is_error());
}

static void fill_history(void) {
    requests_status_t change;
    uint32_t at;
    memset(&change, 0, sizeof change);
    change.at = START + RTFX_HOUR;
    change.request = 1;
    change.by = RTFX_TEO;
    for (at = 0; at < REQUESTS_CHANGES_CAP; at++) {
        change.status = at % 2 == 0 ? REQUESTS_STATUS_PLANNED : REQUESTS_STATUS_NEW;
        rtfx_command(REQUESTS_SET_STATUS, &change, sizeof change);
    }
}

static void t_a_full_history_refuses_edits_but_not_comments(ctest_t *test) {
    CHECK(test, opened_with_one_request());
    fill_history();
    CHECK_EQ_U64(test, rtfx_ctx()->history->n_changes, REQUESTS_CHANGES_CAP);
    edit(RTFX_MIRA, "Export sales by month", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: there is no room for more status changes and edits (4096 in all); nothing was changed. Tell "
                 "the operator.\nR-1 feature idea since 2026-11-27 (was planned) NEW MOVED: Export sales by weekday | "
                 "by Mira Dobreva on 2026-11-27 | no comments\n");
    CHECK(test, rtfx_comment(RTFX_TEO, RTFX_NOW, 1, "Still here."));
}

CTEST_SUITE("reqtool_write",
            {"a_comment_is_added_and_answered_with_the_line", t_a_comment_is_added_and_answered_with_the_line},
            {"a_comment_of_exactly_the_limit_is_accepted_and_one_more_is_not",
             t_a_comment_of_exactly_the_limit_is_accepted_and_one_more_byte_is_not},
            {"a_cyrillic_comment_with_lines_and_tabs_round_trips",
             t_a_cyrillic_comment_with_lines_and_tabs_round_trips},
            {"anyone_may_comment_on_a_finished_or_withdrawn_request",
             t_anyone_may_comment_on_a_finished_or_withdrawn_request},
            {"a_failed_comment_part_answers_not_fully_stored", t_a_failed_comment_part_answers_not_fully_stored},
            {"a_failed_comment_record_changes_nothing", t_a_failed_comment_record_changes_nothing},
            {"no_room_for_comments_is_refused_with_the_line", t_no_room_for_comments_is_refused_with_the_line},
            {"the_author_edits_the_title_and_the_log_gets_record_then_parts",
             t_the_author_edits_the_title_and_the_log_gets_record_then_parts},
            {"editing_both_sends_the_title_parts_then_the_body_parts",
             t_editing_both_sends_the_title_parts_then_the_body_parts},
            {"an_empty_body_removes_the_body", t_an_empty_body_removes_the_body},
            {"an_edit_changes_neither_status_nor_order", t_an_edit_changes_neither_status_nor_order},
            {"someone_else_cannot_edit_and_is_told_to_comment", t_someone_else_cannot_edit_and_is_told_to_comment},
            {"a_finished_request_cannot_be_edited", t_a_finished_request_cannot_be_edited},
            {"a_withdrawn_request_cannot_be_edited", t_a_withdrawn_request_cannot_be_edited},
            {"edited_text_at_the_limits", t_edited_text_at_the_limits},
            {"a_failed_edit_part_answers_not_fully_stored", t_a_failed_edit_part_answers_not_fully_stored},
            {"a_full_history_refuses_edits_but_not_comments", t_a_full_history_refuses_edits_but_not_comments})
