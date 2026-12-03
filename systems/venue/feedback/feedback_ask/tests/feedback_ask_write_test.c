#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

static feedback_comment commented;
static feedback_edit edited;
static ask_bench_request comment_request = {.kind = FEEDBACK_COMMENT, .fixed = &commented,
                                            .fixed_bytes = sizeof commented};
static ask_bench_request edit_request = {.kind = FEEDBACK_EDIT, .fixed = &edited, .fixed_bytes = sizeof edited};

static const char *comment_arguments(const char *text) {
    return ask_bench_join(ask_bench_join("{\"id\":\"R-1\",\"text\":", ask_bench_quoted(text)), "}");
}

static bool comment_sent(const char *text, const char *stored) {
    memset(&commented, 0, sizeof commented);
    commented.request = 1;
    commented.text_bytes = (uint16_t)strlen(stored);
    comment_request.tail = stored;
    return ask_bench_request_is(FEEDBACK_TOOL_COMMENT_ON_REQUEST, comment_arguments(text), &comment_request);
}

static const char *edit_arguments(const char *title, const char *body) {
    const char *arguments = "{\"id\":\"R-1\"";
    if (title != NULL) arguments = ask_bench_join(ask_bench_join(arguments, ",\"title\":"), ask_bench_quoted(title));
    if (body != NULL) arguments = ask_bench_join(ask_bench_join(arguments, ",\"body\":"), ask_bench_quoted(body));
    return ask_bench_join(arguments, "}");
}

static bool edit_sent(const char *arguments, const char *title, const char *body, uint8_t edits) {
    memset(&edited, 0, sizeof edited);
    edited.request = 1;
    edited.edits = edits;
    edited.title_bytes = (uint16_t)strlen(title);
    edited.body_bytes = (uint16_t)strlen(body);
    edit_request.tail = ask_bench_join(title, body);
    return ask_bench_request_is(FEEDBACK_TOOL_EDIT_REQUEST, arguments, &edit_request);
}

static void t_a_comment_is_added_and_answered_with_the_line(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, comment_sent("Per night or per calendar day?", "Per night or per calendar day?"));
}

static void t_a_comment_of_exactly_the_limit_is_accepted_and_one_more_byte_is_not(ctest_t *test) {
    const char *longest = ask_bench_repeat("c", FEEDBACK_COMMENT_MAX);
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, comment_sent(longest, longest));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_COMMENT_ON_REQUEST,
                                  comment_arguments(ask_bench_repeat("c", FEEDBACK_COMMENT_MAX + 1)),
                                  "text is too long: 1025 bytes, the limit is 1024 bytes of UTF-8 (a Latin letter, digit "
                                  "or space is 1 byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 "
                                  "bytes\n"));
}

static void t_a_cyrillic_comment_with_lines_and_tabs_round_trips(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_DARA);
    CHECK(test, comment_sent("Видях го пак.\r\n\tВратата не се отваря\nслед полунощ.",
                             "Видях го пак.\n\tВратата не се отваря\nслед полунощ."));
}

static void t_anyone_may_comment_on_a_finished_or_withdrawn_request(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, ask_bench_seed_status(1, FEEDBACK_STATUS_DECLINED, 0));
    ask_bench_as(ASK_BENCH_DARA);
    CHECK(test, comment_sent("Pity.", "Pity."));
    CHECK(test, ask_bench_seed_status(1, FEEDBACK_STATUS_WITHDRAWN, 0));
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, comment_sent("Noted.", "Noted."));
}

static void t_the_author_edits_the_title_and_the_log_gets_record_then_parts(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, edit_sent(edit_arguments("Export sales by weekday and by month", NULL),
                          "Export sales by weekday and by month", "", FEEDBACK_EDITS_TITLE));
}

static void t_editing_both_sends_the_title_parts_then_the_body_parts(ctest_t *test) {
    const char *body = ask_bench_repeat("w", 60);
    CHECK(test, ask_bench_one_request());
    CHECK(test, edit_sent(edit_arguments("Export sales", body), "Export sales", body, FEEDBACK_EDITS_ALL));
}

static void t_an_empty_body_removes_the_body(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, edit_sent(edit_arguments(NULL, " \r\n "), "", "", FEEDBACK_EDITS_BODY));
}

static void t_someone_else_cannot_edit_and_is_told_to_comment(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, edit_sent(edit_arguments("Hijacked title", NULL), "Hijacked title", "", FEEDBACK_EDITS_TITLE));
}

static void t_a_finished_request_cannot_be_edited(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, ask_bench_seed_status(1, FEEDBACK_STATUS_DONE, 0));
    CHECK(test, edit_sent(edit_arguments("Too late", NULL), "Too late", "", FEEDBACK_EDITS_TITLE));
}

static void t_a_withdrawn_request_cannot_be_edited(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    CHECK(test, ask_bench_seed_status(1, FEEDBACK_STATUS_WITHDRAWN, 0));
    CHECK(test, edit_sent(edit_arguments("Too late", NULL), "Too late", "", FEEDBACK_EDITS_TITLE));
}

static void t_edited_text_at_the_limits(ctest_t *test) {
    const char *title = ask_bench_repeat("t", FEEDBACK_TITLE_MAX);
    const char *body = ask_bench_repeat("b", FEEDBACK_BODY_MAX);
    CHECK(test, ask_bench_one_request());
    CHECK(test, edit_sent(edit_arguments(title, body), title, body, FEEDBACK_EDITS_ALL));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST,
                                  edit_arguments(ask_bench_repeat("t", FEEDBACK_TITLE_MAX + 1), NULL),
                                  "title is too long: 161 bytes, the limit is 160 bytes of UTF-8 (a Latin letter, digit "
                                  "or space is 1 byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 "
                                  "bytes\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_EDIT_REQUEST,
                                  edit_arguments(NULL, ask_bench_repeat("b", FEEDBACK_BODY_MAX + 1)),
                                  "body is too long: 4097 bytes, the limit is 4096 bytes of UTF-8 (a Latin letter, digit "
                                  "or space is 1 byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 "
                                  "bytes\n"));
}

CTEST_SUITE("feedback_ask_write",
            {"a_comment_is_added_and_answered_with_the_line", t_a_comment_is_added_and_answered_with_the_line},
            {"a_comment_of_exactly_the_limit_is_accepted_and_one_more_is_not",
             t_a_comment_of_exactly_the_limit_is_accepted_and_one_more_byte_is_not},
            {"a_cyrillic_comment_with_lines_and_tabs_round_trips",
             t_a_cyrillic_comment_with_lines_and_tabs_round_trips},
            {"anyone_may_comment_on_a_finished_or_withdrawn_request",
             t_anyone_may_comment_on_a_finished_or_withdrawn_request},
            {"the_author_edits_the_title_and_the_log_gets_record_then_parts",
             t_the_author_edits_the_title_and_the_log_gets_record_then_parts},
            {"editing_both_sends_the_title_parts_then_the_body_parts",
             t_editing_both_sends_the_title_parts_then_the_body_parts},
            {"an_empty_body_removes_the_body", t_an_empty_body_removes_the_body},
            {"someone_else_cannot_edit_and_is_told_to_comment", t_someone_else_cannot_edit_and_is_told_to_comment},
            {"a_finished_request_cannot_be_edited", t_a_finished_request_cannot_be_edited},
            {"a_withdrawn_request_cannot_be_edited", t_a_withdrawn_request_cannot_be_edited},
            {"edited_text_at_the_limits", t_edited_text_at_the_limits})
