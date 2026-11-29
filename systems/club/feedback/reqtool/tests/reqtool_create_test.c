#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/reqtool/tests/rtfx.h"

static const char guest_count_line[] =
    "R-1 feature idea since 2026-11-29 NEW: Show tonight's guest count | by Mira Dobreva on 2026-11-29 | no comments\n";

static bool opened(void) {
    return rtfx_open() && rtfx_people();
}

static void create(size_t tool, uint32_t person, const char *title, const char *body) {
    rtfx_as(person, RTFX_NOW);
    rtfx_args_begin();
    rtfx_args_str("title", title);
    if (body != NULL) rtfx_args_str("body", body);
    rtfx_call(tool, rtfx_args_end());
}

static void create_title(const char *title, size_t len) {
    rtfx_as(RTFX_MIRA, RTFX_NOW);
    rtfx_args_begin();
    rtfx_args_text("title", title, len);
    rtfx_call(REQTOOL_REQUEST_FEATURE, rtfx_args_end());
}

static void t_a_feature_is_added_and_answered_with_its_line(ctest_t *test) {
    CHECK(test, opened());
    create(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, "Show tonight's guest count", NULL);
    CHECK_EQ_STR(test, rtfx_text(), rtfx_join("Added R-1.\n", guest_count_line));
    CHECK(test, !rtfx_is_error());
}

static void t_the_record_reaches_the_log_before_the_title_and_body_parts(ctest_t *test) {
    CHECK(test, opened());
    rtfx_mark();
    create(REQTOOL_REPORT_BUG, RTFX_TEO, "Door code screen freezes", rtfx_repeat("0123456789", 12));
    CHECK_EQ_U64(test, rtfx_new_facts(), 5);
    CHECK_EQ_U64(test, rtfx_new_fact_type(0), REQUESTS_OPENED);
    CHECK_EQ_U64(test, rtfx_new_fact_type(1), REQUESTS_TITLE_PART);
    CHECK_EQ_U64(test, rtfx_new_fact_type(2), REQUESTS_BODY_PART);
    CHECK_EQ_U64(test, rtfx_new_fact_type(3), REQUESTS_BODY_PART);
    CHECK_EQ_U64(test, rtfx_new_fact_type(4), REQUESTS_BODY_PART);
}

static void t_a_bug_is_reported_in_the_words_of_a_bug(ctest_t *test) {
    CHECK(test, opened());
    create(REQTOOL_REPORT_BUG, RTFX_TEO, "Calendar shows last week's party as upcoming", "Open the calendar.");
    CHECK_EQ_STR(test, rtfx_text(),
                 "Added R-1.\nR-1 bug reported since 2026-11-29 NEW: Calendar shows last week's party as upcoming | by "
                 "Teo Lazarov on 2026-11-29 | no comments\n");
}

static void t_a_caller_without_a_person_is_refused_and_nothing_is_submitted(ctest_t *test) {
    CHECK(test, opened());
    rtfx_mark();
    create(REQTOOL_REQUEST_FEATURE, 0, "Show tonight's guest count", NULL);
    CHECK_EQ_STR(test, rtfx_text(), "Refused: you are not signed in as a person; nothing was changed.\n");
    CHECK(test, rtfx_is_error());
    CHECK_EQ_U64(test, rtfx_new_facts(), 0);
}

static void t_a_title_of_exactly_the_limit_is_accepted(ctest_t *test) {
    CHECK(test, opened());
    create_title(rtfx_repeat("x", REQUESTS_TITLE_MAX), REQUESTS_TITLE_MAX);
    CHECK(test, !rtfx_is_error());
    CHECK_EQ_U64(test, requests_count(rtfx_ctx()->requests), 1);
    CHECK(test, requests_title_complete(rtfx_ctx()->requests, 1));
}

static void t_a_title_one_byte_over_the_limit_names_the_limit(ctest_t *test) {
    CHECK(test, opened());
    rtfx_mark();
    create_title(rtfx_repeat("x", REQUESTS_TITLE_MAX + 1), REQUESTS_TITLE_MAX + 1);
    CHECK_EQ_STR(test, rtfx_text(),
                 "title is too long: 161 bytes, the limit is 160 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 bytes\n");
    CHECK(test, rtfx_is_error());
    CHECK_EQ_U64(test, rtfx_new_facts(), 0);
}

static void t_cyrillic_letters_count_two_bytes_each(ctest_t *test) {
    CHECK(test, opened());
    create_title(rtfx_repeat("ж", 80), 160);
    CHECK(test, !rtfx_is_error());
    create_title(rtfx_repeat("ж", 81), 162);
    CHECK_EQ_STR(test, rtfx_text(),
                 "title is too long: 162 bytes, the limit is 160 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 2 bytes\n");
}

static void t_emoji_count_four_bytes_each(ctest_t *test) {
    CHECK(test, opened());
    create_title(rtfx_repeat("\xF0\x9F\x8E\xB5", 41), 164);
    CHECK_EQ_STR(test, rtfx_text(),
                 "title is too long: 164 bytes, the limit is 160 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 4 bytes\n");
}

static void t_a_body_of_exactly_the_limit_is_accepted_and_one_more_byte_is_not(ctest_t *test) {
    CHECK(test, opened());
    create(REQTOOL_REPORT_BUG, RTFX_TEO, "Long report", rtfx_repeat("y", REQUESTS_BODY_MAX));
    CHECK(test, !rtfx_is_error());
    CHECK(test, requests_body_complete(rtfx_ctx()->bodies, 1));
    CHECK_EQ_U64(test, requests_body(rtfx_ctx()->bodies, 1).len, REQUESTS_BODY_MAX);
    create(REQTOOL_REPORT_BUG, RTFX_TEO, "Long report", rtfx_repeat("y", REQUESTS_BODY_MAX + 1));
    CHECK_EQ_STR(test, rtfx_text(),
                 "body is too long: 4097 bytes, the limit is 4096 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 bytes\n");
    CHECK_EQ_U64(test, requests_count(rtfx_ctx()->requests), 1);
}

static void t_carriage_returns_are_dropped_and_the_ends_trimmed(ctest_t *test) {
    CHECK(test, opened());
    create(REQTOOL_REPORT_BUG, RTFX_TEO, " \t Card reader\r beeps \r\n", "\r\n  First line\r\nsecond line\r\n\n ");
    CHECK(test, !rtfx_is_error());
    CHECK(test, core_str_eq(requests_title(rtfx_ctx()->requests, 1), core_str_from_cstr("Card reader beeps")));
    CHECK(test, core_str_eq(requests_body(rtfx_ctx()->bodies, 1), core_str_from_cstr("First line\nsecond line")));
}

static void t_sizes_are_counted_after_dropping_carriage_returns(ctest_t *test) {
    CHECK(test, opened());
    create_title(rtfx_join(rtfx_repeat("x\r", REQUESTS_TITLE_MAX), "x"), 2 * REQUESTS_TITLE_MAX + 1);
    CHECK_EQ_STR(test, rtfx_text(),
                 "title is too long: 161 bytes, the limit is 160 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 bytes\n");
    create_title(rtfx_repeat("x\r", REQUESTS_TITLE_MAX), 2 * REQUESTS_TITLE_MAX);
    CHECK(test, !rtfx_is_error());
}

static void t_a_multi_part_cyrillic_text_round_trips(ctest_t *test) {
    const char *body = rtfx_join(rtfx_repeat("Опашката на бара расте всяка вечер.\n", 20), "Край");
    CHECK(test, opened());
    create(REQTOOL_REQUEST_FEATURE, RTFX_DARA, "Поръчки от масата без чакане на бара", body);
    CHECK(test, !rtfx_is_error());
    CHECK(test, core_str_eq(requests_title(rtfx_ctx()->requests, 1),
                            core_str_from_cstr("Поръчки от масата без чакане на бара")));
    CHECK(test, core_str_eq(requests_body(rtfx_ctx()->bodies, 1), core_str_from_cstr(body)));
}

static void t_a_failed_part_answers_not_fully_stored_with_an_incomplete_line(ctest_t *test) {
    CHECK(test, opened());
    rtfx_fail_submit(2);
    create(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, "Show tonight's guest count", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Added R-1, but its text was not fully stored; call edit_request with id R-1 and the same title and "
                 "body to send it again.\nR-1 feature idea since 2026-11-29 NEW INCOMPLETE: (title not fully "
                 "received) | by Mira Dobreva on 2026-11-29 | no comments\n");
    CHECK(test, rtfx_is_error());
}

static void t_a_failed_body_part_stops_the_sending(ctest_t *test) {
    CHECK(test, opened());
    rtfx_mark();
    rtfx_fail_submit(4);
    create(REQTOOL_REPORT_BUG, RTFX_TEO, "Door code screen freezes", rtfx_repeat("0123456789", 12));
    CHECK(test, rtfx_is_error());
    CHECK_EQ_U64(test, rtfx_new_facts(), 3);
    CHECK(test, requests_title_complete(rtfx_ctx()->requests, 1));
    CHECK(test, !requests_body_complete(rtfx_ctx()->bodies, 1));
}

static void t_a_failed_record_submit_changes_nothing(ctest_t *test) {
    CHECK(test, opened());
    rtfx_fail_submit(1);
    create(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, "Show tonight's guest count", NULL);
    CHECK_EQ_STR(test, rtfx_text(), "the server could not store the change; nothing was changed\n");
    CHECK(test, rtfx_is_error());
    CHECK_EQ_U64(test, requests_count(rtfx_ctx()->requests), 0);
}

static void fill_requests(void) {
    requests_open_t open;
    uint32_t at;
    memset(&open, 0, sizeof open);
    open.at = RTFX_NOW;
    open.author = RTFX_TEO;
    open.title_len = 1;
    open.kind = REQUESTS_FEATURE;
    for (at = 0; at < REQUESTS_CAP; at++) rtfx_command(REQUESTS_OPEN, &open, sizeof open);
}

static void t_a_full_list_refuses_a_new_request(ctest_t *test) {
    CHECK(test, opened());
    fill_requests();
    CHECK_EQ_U64(test, requests_count(rtfx_ctx()->requests), REQUESTS_CAP);
    create(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, "Show tonight's guest count", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: the list of requests is full (1024 requests); nothing was added. Tell the operator.\n");
    CHECK(test, rtfx_is_error());
}

static void t_a_too_small_answer_buffer_fails_the_call(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_MIRA, RTFX_NOW);
    CHECK(test, !rtfx_call_raw(REQTOOL_REQUEST_FEATURE, "{\"title\":\"Show tonight's guest count\"}", 8));
    CHECK_EQ_U64(test, requests_count(rtfx_ctx()->requests), 0);
}

CTEST_SUITE("reqtool_create",
            {"a_feature_is_added_and_answered_with_its_line", t_a_feature_is_added_and_answered_with_its_line},
            {"the_record_reaches_the_log_before_the_title_and_body_parts",
             t_the_record_reaches_the_log_before_the_title_and_body_parts},
            {"a_bug_is_reported_in_the_words_of_a_bug", t_a_bug_is_reported_in_the_words_of_a_bug},
            {"a_caller_without_a_person_is_refused_and_nothing_is_submitted",
             t_a_caller_without_a_person_is_refused_and_nothing_is_submitted},
            {"a_title_of_exactly_the_limit_is_accepted", t_a_title_of_exactly_the_limit_is_accepted},
            {"a_title_one_byte_over_the_limit_names_the_limit", t_a_title_one_byte_over_the_limit_names_the_limit},
            {"cyrillic_letters_count_two_bytes_each", t_cyrillic_letters_count_two_bytes_each},
            {"emoji_count_four_bytes_each", t_emoji_count_four_bytes_each},
            {"a_body_of_exactly_the_limit_is_accepted_and_one_more_byte_is_not",
             t_a_body_of_exactly_the_limit_is_accepted_and_one_more_byte_is_not},
            {"carriage_returns_are_dropped_and_the_ends_trimmed", t_carriage_returns_are_dropped_and_the_ends_trimmed},
            {"sizes_are_counted_after_dropping_carriage_returns",
             t_sizes_are_counted_after_dropping_carriage_returns},
            {"a_multi_part_cyrillic_text_round_trips", t_a_multi_part_cyrillic_text_round_trips},
            {"a_failed_part_answers_not_fully_stored_with_an_incomplete_line",
             t_a_failed_part_answers_not_fully_stored_with_an_incomplete_line},
            {"a_failed_body_part_stops_the_sending", t_a_failed_body_part_stops_the_sending},
            {"a_failed_record_submit_changes_nothing", t_a_failed_record_submit_changes_nothing},
            {"a_full_list_refuses_a_new_request", t_a_full_list_refuses_a_new_request},
            {"a_too_small_answer_buffer_fails_the_call", t_a_too_small_answer_buffer_fails_the_call})
