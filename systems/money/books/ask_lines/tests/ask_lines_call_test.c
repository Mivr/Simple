#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_lines/tests/ask_lines_bench.h"

enum { LINES_TOOL = ASK_LINES_TOOL_LINES, ACCOUNTS_TOOL = ASK_LINES_TOOL_ACCOUNTS };

static const char empty_object[] = "{}";
static bench_capture capture;

static bool world(void) {
    bench_account_seed pay = {"pay-old", NULL, BOOKS_ACCOUNT_BANK, 0, BENCH_EUR, ask_lines_bench_day("2025-03-01")};
    if (!ask_lines_bench_start() || ask_lines_bench_account(&pay) != 1) return false;
    ask_lines_bench_files(2);
    return true;
}

static bench_scene scene_of(const char *arguments) {
    bench_scene scene = {.tail = (const unsigned char *)arguments, .tail_bytes = (uint32_t)strlen(arguments),
                         .scratch_bytes = sizeof(ask_lines_scratch), .reads = BENCH_READS};
    return scene;
}

static bool direct_answer(books_answered *answered) {
    if (capture.commits != 1u || capture.reserved_kind != BOOKS_ANSWERED_LINES) return false;
    if (capture.reserved_bytes < sizeof(books_answered)) return false;
    memcpy(answered, capture.bytes, sizeof *answered);
    return true;
}

static bool direct_says(uint8_t outcome) {
    books_answered answered;
    return direct_answer(&answered) && answered.outcome == outcome;
}

static bool direct_drops(const call_request *call) {
    bench_scene scene = scene_of(empty_object);
    ask_lines_bench_direct(&scene, call, BENCH_TIME_US, &capture);
    return capture.reserves == 0u && capture.commits == 0u;
}

static void t_an_envelope_out_of_range_is_dropped(ctest_t *test) {
    call_request call = ask_lines_bench_call(ACCOUNTS_TOOL, 2);
    CHECK(test, world());
    CHECK(test, !direct_drops(&call));
    call.address.system = 0;
    CHECK(test, direct_drops(&call));
    call = ask_lines_bench_call(ACCOUNTS_TOOL, 2);
    call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, direct_drops(&call));
    call = ask_lines_bench_call(ACCOUNTS_TOOL, 2);
    call.ticket.caller = 0;
    CHECK(test, direct_drops(&call));
    call = ask_lines_bench_call(ACCOUNTS_TOOL, 2);
    call.ticket.reserved = 1;
    CHECK(test, direct_drops(&call));
    call = ask_lines_bench_call(CALL_TOOL_MAX + 1u, 2);
    CHECK(test, direct_drops(&call));
    call = ask_lines_bench_call(ACCOUNTS_TOOL, CALL_ARGS_MAX + 1u);
    CHECK(test, direct_drops(&call));
}

static void t_tools_of_the_other_groups_are_left_alone(ctest_t *test) {
    CHECK(test, world());
    for (uint16_t tool = ASK_LINES_TOOLS; tool < BOOKS_TOOLS; tool++) {
        CHECK(test, ask_lines_bench_ask(tool, empty_object) == EVTEST_OK);
        CHECK(test, ask_lines_bench_outputs() == 0u);
    }
}

static void t_a_tool_past_the_books_family_is_broken(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, ask_lines_bench_broken(BOOKS_TOOLS, empty_object));
    CHECK(test, ask_lines_bench_broken(CALL_TOOL_MAX, empty_object));
}

static void t_a_tail_unlike_the_arguments_is_broken(ctest_t *test) {
    call_request call = ask_lines_bench_call(ACCOUNTS_TOOL, 3);
    bench_scene scene = scene_of(empty_object);
    CHECK(test, world());
    ask_lines_bench_direct(&scene, &call, BENCH_TIME_US, &capture);
    CHECK(test, direct_says(BOOKS_OUTCOME_BROKEN));
    scene = scene_of("{\"month\":");
    call = ask_lines_bench_call(ACCOUNTS_TOOL, scene.tail_bytes);
    ask_lines_bench_direct(&scene, &call, BENCH_TIME_US, &capture);
    CHECK(test, direct_says(BOOKS_OUTCOME_BROKEN));
}

static void t_missing_books_or_scratch_answer_broken(ctest_t *test) {
    call_request call = ask_lines_bench_call(ACCOUNTS_TOOL, 2);
    bench_scene scene = scene_of(empty_object);
    CHECK(test, world());
    scene.reads = 1;
    ask_lines_bench_direct(&scene, &call, BENCH_TIME_US, &capture);
    CHECK(test, direct_says(BOOKS_OUTCOME_BROKEN));
    scene.reads = 0;
    ask_lines_bench_direct(&scene, &call, BENCH_TIME_US, &capture);
    CHECK(test, direct_says(BOOKS_OUTCOME_BROKEN));
    scene = scene_of(empty_object);
    scene.scratch_bytes = 0;
    ask_lines_bench_direct(&scene, &call, BENCH_TIME_US, &capture);
    CHECK(test, direct_says(BOOKS_OUTCOME_BROKEN));
    scene.scratch_bytes = sizeof(ask_lines_scratch) - 1u;
    ask_lines_bench_direct(&scene, &call, BENCH_TIME_US, &capture);
    CHECK(test, direct_says(BOOKS_OUTCOME_BROKEN));
    scene = scene_of(empty_object);
    ask_lines_bench_direct(&scene, &call, BENCH_TIME_US, &capture);
    CHECK(test, direct_says(BOOKS_OUTCOME_READ));
}

static void t_accounts_read_this_month_or_the_month_given(ctest_t *test) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_READ, .month_day = ask_lines_bench_day("2026-12-01")};
    CHECK(test, world());
    CHECK(test, ask_lines_bench_answered(ACCOUNTS_TOOL, empty_object, &answered, NULL));
    answered.month_day = ask_lines_bench_day("2026-02-01");
    answered.month_given = 1;
    CHECK(test, ask_lines_bench_answered(ACCOUNTS_TOOL, "{\"month\":\"2026-02\"}", &answered, NULL));
}

static books_answered lines_read(const char *from, const char *until) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_READ, .from_day = ask_lines_bench_day(from), .to_day = ask_lines_bench_day(until),
                               .source = BOOKS_FROM_BANK, .status = BOOKS_STATUS_UNMATCHED};
    return answered;
}

static void t_lines_read_last_month_by_default(ctest_t *test) {
    books_answered answered = lines_read("2026-11-01", "2026-11-30");
    CHECK(test, world());
    answered.month_day = answered.from_day;
    CHECK(test, ask_lines_bench_answered(LINES_TOOL, empty_object, &answered, NULL));
    answered = lines_read("2026-02-01", "2026-02-28");
    answered.month_day = answered.from_day;
    answered.month_given = 1;
    answered.source = BOOKS_FROM_CASH;
    answered.status = BOOKS_STATUS_ALL;
    answered.offset = 100;
    CHECK(test, ask_lines_bench_answered(LINES_TOOL, "{\"month\":\"2026-02\",\"source\":\"cash\",\"status\":\"all\",\"offset\":100}",
                               &answered, NULL));
}

static void t_lines_read_a_range_of_an_account(ctest_t *test) {
    books_answered answered = lines_read("2026-10-01", "2026-12-01");
    CHECK(test, world());
    answered.account = 1;
    answered.status = BOOKS_STATUS_MATCHED;
    CHECK(test, ask_lines_bench_answered(LINES_TOOL,
                               "{\"from_date\":\"2026-10-01\",\"to_date\":\"2026-12-01\",\"account\":\"pay-old\","
                               "\"status\":\"matched\"}",
                               &answered, NULL));
}

static void check_range_joins(ctest_t *test) {
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"month\":\"2026-11\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-02\"}",
                              "month: give either month or from_date and to_date.\n"));
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"from_date\":\"2026-11-01\"}", "to_date: required with from_date.\n"));
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"to_date\":\"2026-11-01\"}", "from_date: required with to_date.\n"));
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"from_date\":\"2026-11-02\",\"to_date\":\"2026-11-01\"}",
                              "to_date: must not be before from_date.\n"));
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"from_date\":\"2026-10-01\",\"to_date\":\"2026-12-02\"}",
                              "to_date: give at most 62 days from from_date.\n"));
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"account\":\"1\",\"source\":\"cash\"}", "account: not with source cash.\n"));
}

static void t_lines_range_errors_in_order(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"source\":\"till\"}", "source: give bank or cash.\n"));
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"status\":\"open\"}", "status: give unmatched, matched or all.\n"));
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"offset\":16385}", "offset: give a whole number from 0 to 16384.\n"));
    CHECK(test, ask_lines_bench_refused(LINES_TOOL, "{\"account\":\"cash\"}", "account: give an account label or id from accounts.\n"));
    check_range_joins(test);
}

static void t_an_unknown_time_reads_the_first_months(ctest_t *test) {
    call_request call = ask_lines_bench_call(LINES_TOOL, 2);
    bench_scene scene = scene_of(empty_object);
    books_answered answered;
    bool answers = false;
    CHECK(test, world());
    ask_lines_bench_direct(&scene, &call, INT64_MIN, &capture);
    answers = direct_answer(&answered);
    CHECK(test, answers && answered.from_day == BOOKS_DAY_MIN);
    CHECK(test, answers && answered.to_day == ask_lines_bench_day("2000-01-31"));
    call = ask_lines_bench_call(ACCOUNTS_TOOL, 2);
    ask_lines_bench_direct(&scene, &call, INT64_MAX, &capture);
    answers = direct_answer(&answered);
    CHECK(test, answers && answered.month_day == ask_lines_bench_day("2099-12-01"));
}

CTEST_SUITE("ask_lines_call", {"an_envelope_out_of_range_is_dropped", t_an_envelope_out_of_range_is_dropped},
            {"tools_of_the_other_groups_are_left_alone", t_tools_of_the_other_groups_are_left_alone},
            {"a_tool_past_the_books_family_is_broken", t_a_tool_past_the_books_family_is_broken},
            {"a_tail_unlike_the_arguments_is_broken", t_a_tail_unlike_the_arguments_is_broken},
            {"missing_books_or_scratch_answer_broken", t_missing_books_or_scratch_answer_broken},
            {"accounts_read_this_month_or_the_month_given", t_accounts_read_this_month_or_the_month_given},
            {"lines_read_last_month_by_default", t_lines_read_last_month_by_default},
            {"lines_read_a_range_of_an_account", t_lines_read_a_range_of_an_account},
            {"lines_range_errors_in_order", t_lines_range_errors_in_order},
            {"an_unknown_time_reads_the_first_months", t_an_unknown_time_reads_the_first_months})
