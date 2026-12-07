#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_bench.h"

static const char limit_text[] = "limit must be an integer from 1 to 50";
static const char unknown_text[] = "unknown argument; the arguments are limit and brand";

static ask_bench_book book;

static bool setup(void) {
    return calendar_ask_bench_open() && ask_bench_brand(1, "Party Hall") && calendar_ask_bench_event(1, 0);
}

static void expect_tool_error(ctest_t *test, const char *arguments, const char *message) {
    CHECK(test, setup());
    CHECK(test, calendar_ask_bench_refused(CALENDAR_ASK_UPCOMING, arguments, message));
    CHECK(test, strchr(message, '\n') == NULL);
}

static void expect_accepted(ctest_t *test, const char *arguments, uint8_t limit, uint8_t brand) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_UPCOMING, .limit = limit, .brand = brand};
    CHECK(test, setup());
    CHECK(test, calendar_ask_bench_read_is(CALENDAR_ASK_UPCOMING, arguments, &answered));
}

static void t_limit_zero_is_rejected(ctest_t *test) {
    expect_tool_error(test, "{\"limit\":0}", limit_text);
}

static void t_limit_fifty_one_is_rejected(ctest_t *test) {
    expect_tool_error(test, "{\"limit\":51}", limit_text);
}

static void t_negative_limit_is_rejected(ctest_t *test) {
    expect_tool_error(test, "{\"limit\":-3}", limit_text);
}

static void t_limit_given_as_a_string_is_rejected(ctest_t *test) {
    expect_tool_error(test, "{\"limit\":\"5\"}", limit_text);
}

static void t_limit_with_a_fraction_is_rejected(ctest_t *test) {
    expect_tool_error(test, "{\"limit\":2.5}", limit_text);
}

static void t_limit_null_and_bool_are_rejected(ctest_t *test) {
    expect_tool_error(test, "{\"limit\":null}", limit_text);
    expect_tool_error(test, "{\"limit\":true}", limit_text);
}

static void t_limits_one_and_fifty_are_accepted(ctest_t *test) {
    expect_accepted(test, "{\"limit\":1}", 1, 0);
    expect_accepted(test, "{\"limit\":50}", 50, 0);
}

static void t_unknown_brand_is_a_tool_error(ctest_t *test) {
    expect_tool_error(test, "{\"brand\":\"No Such Brand\"}", "unknown brand");
    expect_tool_error(test, "{\"brand\":\"\"}", "unknown brand");
    expect_tool_error(test, "{\"brand\":\"Party Hal\"}", "unknown brand");
}

static void t_brand_that_is_not_a_string_is_a_tool_error(ctest_t *test) {
    expect_tool_error(test, "{\"brand\":1}", "brand must be a string");
    expect_tool_error(test, "{\"brand\":null}", "brand must be a string");
}

static void t_arguments_that_are_not_an_object_are_a_tool_error(ctest_t *test) {
    CHECK(test, setup());
    CHECK(test, ask_bench_broken(CALENDAR_ASK_UPCOMING, "[]"));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_UPCOMING, "5"));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_UPCOMING, "\"limit\""));
    CHECK(test, ask_bench_broken(CALENDAR_ASK_UPCOMING, "null"));
}

static void t_unknown_argument_is_a_tool_error(ctest_t *test) {
    expect_tool_error(test, "{\"limits\":5}", unknown_text);
    expect_tool_error(test, "{\"limit\":5,\"Brand\":\"Party Hall\"}", unknown_text);
}

static void t_null_or_empty_arguments_are_accepted(ctest_t *test) {
    expect_accepted(test, "{}", CALENDAR_ASK_LIMIT_DEFAULT, 0);
}

static void t_both_arguments_together_are_accepted(ctest_t *test) {
    expect_accepted(test, "{\"limit\":5,\"brand\":\"party hall\"}", 5, 1);
}

static void t_a_failing_call_leaves_nothing_but_the_message(ctest_t *test) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    calendar_answered answered;
    CHECK(test, setup());
    CHECK_EQ_I64(test, calendar_ask_bench_ask(CALENDAR_ASK_UPCOMING, "{\"limit\":0}"), EVTEST_OK);
    CHECK_EQ_U64(test, calendar_ask_bench_outputs(), 1);
    CHECK(test, calendar_ask_bench_output_payload(0, &payload, &bytes));
    CHECK_EQ_U64(test, bytes, CALENDAR_ANSWERED_BYTES + strlen(limit_text));
    memcpy(&answered, payload, sizeof answered);
    CHECK_EQ_U64(test, answered.text_bytes, strlen(limit_text));
    CHECK_EQ_U64(test, answered.limit, 0);
    CHECK_EQ_U64(test, answered.brand, 0);
}

static void t_missing_calendar_is_a_tool_error(ctest_t *test) {
    static const char arguments[] = "{}";
    static const char internal_failure[] = "the calendar is not available";
    call_request call = calendar_ask_bench_call(CALENDAR_ASK_UPCOMING, sizeof arguments - 1u);
    ask_bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u,
                             .scratch_bytes = sizeof(calendar_ask_scratch)};
    calendar_answered answered;
    book.without_state = true;
    calendar_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK_EQ_U64(test, book.reserved_bytes, CALENDAR_ANSWERED_BYTES + strlen(internal_failure));
    memcpy(&answered, book.bytes, sizeof answered);
    CHECK_EQ_U64(test, answered.outcome, CALENDAR_OUTCOME_BROKEN);
    CHECK(test, memcmp(book.bytes + sizeof answered, internal_failure, strlen(internal_failure)) == 0);
    book.without_state = false;
}

CTEST_SUITE("calendar_ask_args", {"limit_zero_is_rejected", t_limit_zero_is_rejected},
            {"limit_fifty_one_is_rejected", t_limit_fifty_one_is_rejected},
            {"negative_limit_is_rejected", t_negative_limit_is_rejected},
            {"limit_given_as_a_string_is_rejected", t_limit_given_as_a_string_is_rejected},
            {"limit_with_a_fraction_is_rejected", t_limit_with_a_fraction_is_rejected},
            {"limit_null_and_bool_are_rejected", t_limit_null_and_bool_are_rejected},
            {"limits_one_and_fifty_are_accepted", t_limits_one_and_fifty_are_accepted},
            {"unknown_brand_is_a_tool_error", t_unknown_brand_is_a_tool_error},
            {"brand_that_is_not_a_string_is_a_tool_error", t_brand_that_is_not_a_string_is_a_tool_error},
            {"arguments_that_are_not_an_object_are_a_tool_error", t_arguments_that_are_not_an_object_are_a_tool_error},
            {"unknown_argument_is_a_tool_error", t_unknown_argument_is_a_tool_error},
            {"null_or_empty_arguments_are_accepted", t_null_or_empty_arguments_are_accepted},
            {"both_arguments_together_are_accepted", t_both_arguments_together_are_accepted},
            {"a_failing_call_leaves_nothing_but_the_message", t_a_failing_call_leaves_nothing_but_the_message},
            {"missing_calendar_is_a_tool_error", t_missing_calendar_is_a_tool_error})
