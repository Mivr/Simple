#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

static void t_ids_are_read_in_every_accepted_form(ctest_t *test) {
    static const char *const forms[] = {"{\"id\":\"R-1\"}", "{\"id\":\"r-1\"}", "{\"id\":\" 1 \"}",
                                        "{\"id\":\"\\tR-0001\\n\"}", "{\"id\":1}"};
    feedback_answered shown = {.request = 1};
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    for (size_t index = 0; index < sizeof forms / sizeof forms[0]; index++) {
        CHECK(test, ask_bench_read_is(FEEDBACK_TOOL_GET_REQUEST, forms[index], &shown));
    }
}

static void t_a_bad_id_is_named(ctest_t *test) {
    static const char *const bad[] = {"\"R-\"", "\"X-1\"", "\"R-0\"", "\"R 1\"", "\"R-1a\"", "\"4294967296\"",
                                      "\"\"", "0", "-1", "1.5", "4294967296", "true", "null", "[1]"};
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, ask_bench_join(ask_bench_join("{\"id\":", bad[index]), "}"),
                                      "id must be a request id such as R-12\n"));
    }
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, "{}", "id is required\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":\"R-4294967295\"}",
                                  "id: there is no request R-4294967295\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_WITHDRAW_REQUEST, "{\"id\":2}", "id: there is no request R-2\n"));
}

static void t_every_tool_that_names_a_request_checks_that_it_exists(ctest_t *test) {
    static const uint16_t tools[] = {FEEDBACK_TOOL_GET_REQUEST, FEEDBACK_TOOL_COMMENT_ON_REQUEST,
                                     FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_TOOL_WITHDRAW_REQUEST,
                                     FEEDBACK_TOOL_SET_REQUEST_STATUS};
    CHECK(test, ask_bench_one_request());
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK(test, ask_bench_refused(tools[index], "{\"id\":\"R-2\"}", "id: there is no request R-2\n"));
        CHECK(test, ask_bench_refused(tools[index], "{}", "id is required\n"));
    }
}

static void t_a_stored_count_past_the_list_reads_only_the_list(ctest_t *test) {
    static requests_book book;
    feedback_answered shown = {.request = FEEDBACK_CAP};
    memset(&book, 0, sizeof book);
    book.n_requests = UINT32_MAX;
    CHECK(test, ask_bench_reset());
    CHECK(test, evtest_kit_preset(feedback_ask_bench_kit(), "feedback.book", &book, sizeof book) == EVTEST_OK);
    CHECK(test, ask_bench_read_is(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":1024}", &shown));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":1025}", "id: there is no request R-1025\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_LIST_REQUESTS, "{\"offset\":1024}",
                                  "offset must be an integer from 0 to 1023\n"));
}

CTEST_SUITE("feedback_ask_ids", {"ids_are_read_in_every_accepted_form", t_ids_are_read_in_every_accepted_form},
            {"a_bad_id_is_named", t_a_bad_id_is_named},
            {"every_tool_that_names_a_request_checks_that_it_exists",
             t_every_tool_that_names_a_request_checks_that_it_exists},
            {"a_stored_count_past_the_list_reads_only_the_list", t_a_stored_count_past_the_list_reads_only_the_list})
