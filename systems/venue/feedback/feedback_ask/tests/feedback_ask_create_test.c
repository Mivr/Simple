#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

static const char too_long_middle[] = " bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most "
                                      "emoji 4); shorten it by at least ";

static feedback_open opened;
static ask_bench_request open_request = {.kind = FEEDBACK_OPEN, .fixed = &opened, .fixed_bytes = sizeof opened};

static const char *create_arguments(const char *title, const char *body) {
    const char *arguments = ask_bench_join("{\"title\":", ask_bench_quoted(title));
    if (body != NULL) arguments = ask_bench_join(ask_bench_join(arguments, ",\"body\":"), ask_bench_quoted(body));
    return ask_bench_join(arguments, "}");
}

static bool created(uint16_t tool, const char *arguments, const char *title, const char *body) {
    memset(&opened, 0, sizeof opened);
    opened.kind = tool == FEEDBACK_TOOL_REPORT_BUG ? FEEDBACK_KIND_BUG : FEEDBACK_KIND_FEATURE;
    opened.title_bytes = (uint16_t)strlen(title);
    opened.body_bytes = body == NULL ? 0u : (uint16_t)strlen(body);
    open_request.tail = body == NULL ? title : ask_bench_join(title, body);
    return ask_bench_request_is(tool, arguments, &open_request);
}

static const char *too_long(const char *name, const char *length, const char *over) {
    const char *text = ask_bench_join(ask_bench_join(name, " is too long: "), length);
    text = ask_bench_join(ask_bench_join(text, " bytes, the limit is "), strcmp(name, "title") == 0 ? "160" : "4096");
    return ask_bench_join(ask_bench_join(ask_bench_join(text, too_long_middle), over), " bytes\n");
}

static void t_a_feature_is_added_and_answered_with_its_line(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, created(FEEDBACK_TOOL_REQUEST_FEATURE, create_arguments("Show tonight's guest count", NULL),
                        "Show tonight's guest count", NULL));
}

static void t_the_record_reaches_the_log_before_the_title_and_body_parts(ctest_t *test) {
    const char *body = ask_bench_repeat("0123456789", 12);
    CHECK(test, ask_bench_reset());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, created(FEEDBACK_TOOL_REPORT_BUG, create_arguments("Door code screen freezes", body),
                        "Door code screen freezes", body));
    CHECK_EQ_U64(test, ask_bench_outputs(), 1);
}

static void t_a_bug_is_reported_in_the_words_of_a_bug(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, created(FEEDBACK_TOOL_REPORT_BUG,
                        create_arguments("Calendar shows last week's party as upcoming", "Open the calendar."),
                        "Calendar shows last week's party as upcoming", "Open the calendar."));
}

static void t_a_caller_without_a_person_is_refused_and_nothing_is_submitted(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    ask_bench_as(0);
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE, create_arguments("Show tonight's guest count", NULL),
                                  "Refused: you are not signed in as a person; nothing was changed.\n"));
    CHECK_EQ_U64(test, ask_bench_outputs(), 1);
}

static void t_a_title_of_exactly_the_limit_is_accepted(ctest_t *test) {
    const char *title = ask_bench_repeat("x", FEEDBACK_TITLE_MAX);
    CHECK(test, ask_bench_reset());
    CHECK(test, created(FEEDBACK_TOOL_REQUEST_FEATURE, create_arguments(title, NULL), title, NULL));
}

static void t_a_title_one_byte_over_the_limit_names_the_limit(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE,
                                  create_arguments(ask_bench_repeat("x", FEEDBACK_TITLE_MAX + 1), NULL),
                                  "title is too long: 161 bytes, the limit is 160 bytes of UTF-8 (a Latin letter, digit "
                                  "or space is 1 byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 "
                                  "bytes\n"));
}

static void t_cyrillic_letters_count_two_bytes_each(ctest_t *test) {
    const char *title = ask_bench_repeat("ж", 80);
    CHECK(test, ask_bench_reset());
    CHECK(test, created(FEEDBACK_TOOL_REQUEST_FEATURE, create_arguments(title, NULL), title, NULL));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE, create_arguments(ask_bench_repeat("ж", 81), NULL),
                                  too_long("title", "162", "2")));
}

static void t_emoji_count_four_bytes_each(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE,
                                  create_arguments(ask_bench_repeat("\xF0\x9F\x8E\xB5", 41), NULL),
                                  too_long("title", "164", "4")));
}

static void t_a_body_of_exactly_the_limit_is_accepted_and_one_more_byte_is_not(ctest_t *test) {
    const char *body = ask_bench_repeat("y", FEEDBACK_BODY_MAX);
    CHECK(test, ask_bench_reset());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, created(FEEDBACK_TOOL_REPORT_BUG, create_arguments("Long report", body), "Long report", body));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_REPORT_BUG,
                                  create_arguments("Long report", ask_bench_repeat("y", FEEDBACK_BODY_MAX + 1)),
                                  too_long("body", "4097", "1")));
}

static void t_carriage_returns_are_dropped_and_the_ends_trimmed(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, created(FEEDBACK_TOOL_REPORT_BUG,
                        create_arguments(" \t Card reader\r beeps \r\n", "\r\n  First line\r\nsecond line\r\n\n "),
                        "Card reader beeps", "First line\nsecond line"));
}

static void t_sizes_are_counted_after_dropping_carriage_returns(ctest_t *test) {
    const char *title = ask_bench_repeat("x", FEEDBACK_TITLE_MAX);
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_REQUEST_FEATURE,
                                  create_arguments(ask_bench_join(ask_bench_repeat("x\r", FEEDBACK_TITLE_MAX), "x"), NULL),
                                  too_long("title", "161", "1")));
    CHECK(test, created(FEEDBACK_TOOL_REQUEST_FEATURE,
                        create_arguments(ask_bench_repeat("x\r", FEEDBACK_TITLE_MAX), NULL), title, NULL));
}

static void t_a_multi_part_cyrillic_text_round_trips(ctest_t *test) {
    const char *body = ask_bench_join(ask_bench_repeat("Опашката на бара расте всяка вечер.\n", 20), "Край");
    const char *title = "Поръчки от масата без чакане на бара";
    CHECK(test, ask_bench_reset());
    ask_bench_as(ASK_BENCH_DARA);
    CHECK(test, created(FEEDBACK_TOOL_REQUEST_FEATURE, create_arguments(title, body), title, body));
}

CTEST_SUITE("feedback_ask_create",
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
            {"a_multi_part_cyrillic_text_round_trips", t_a_multi_part_cyrillic_text_round_trips})
