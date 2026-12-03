#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

static bool shown_from(const char *arguments, uint32_t request, uint32_t newest) {
    feedback_answered answered = {.request = request, .position = newest};
    ask_bench_as(ASK_BENCH_DARA);
    return ask_bench_read_is(FEEDBACK_TOOL_GET_REQUEST, arguments, &answered);
}

static bool chatty_request(void) {
    return ask_bench_reset() && ask_bench_seed(ASK_BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Chatty request") == 1u &&
           ask_bench_seed_comments(1, 25);
}

static void t_the_newest_twenty_comments_are_shown_and_the_rest_named(ctest_t *test) {
    CHECK(test, chatty_request());
    CHECK(test, shown_from("{\"id\":\"R-1\"}", 1, 25));
    CHECK(test, shown_from("{\"id\":\"R-1\",\"comments_from\":5}", 1, 5));
}

static void t_comments_from_counts_back_from_the_given_comment(ctest_t *test) {
    CHECK(test, chatty_request());
    CHECK(test, shown_from("{\"id\":\"R-1\",\"comments_from\":21}", 1, 21));
    CHECK(test, shown_from("{\"id\":\"R-1\",\"comments_from\":1}", 1, 1));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":\"R-1\",\"comments_from\":26}",
                                  "comments_from must be an integer from 1 to 25\n"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":\"R-1\",\"comments_from\":0}",
                                  "comments_from must be an integer from 1 to 25\n"));
}

static void t_comments_from_on_a_request_without_comments_accepts_only_one(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_seed(ASK_BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Quiet request") == 1u);
    CHECK(test, shown_from("{\"id\":\"R-1\",\"comments_from\":1}", 1, 1));
    CHECK(test, shown_from("{\"id\":\"R-1\"}", 1, 0));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":\"R-1\",\"comments_from\":2}",
                                  "comments_from must be an integer from 1 to 1\n"));
}

static void t_only_the_comments_of_the_request_count(ctest_t *test) {
    CHECK(test, chatty_request());
    CHECK(test, ask_bench_seed(ASK_BENCH_TEO, FEEDBACK_KIND_BUG, "Lights stay on") == 2u);
    CHECK(test, ask_bench_seed_comments(2, 3));
    CHECK(test, ask_bench_seed_comments(1, 1));
    CHECK(test, shown_from("{\"id\":2}", 2, 3));
    CHECK(test, shown_from("{\"id\":1}", 1, 26));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, "{\"id\":2,\"comments_from\":4}",
                                  "comments_from must be an integer from 1 to 3\n"));
}

static void t_comments_from_takes_only_an_integer(ctest_t *test) {
    static const char *const bad[] = {"\"5\"", "2.5", "true", "null", "[]"};
    CHECK(test, chatty_request());
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        const char *arguments = ask_bench_join(ask_bench_join("{\"id\":1,\"comments_from\":", bad[index]), "}");
        CHECK(test, ask_bench_refused(FEEDBACK_TOOL_GET_REQUEST, arguments,
                                      "comments_from must be an integer from 1 to 25\n"));
    }
}

CTEST_SUITE("feedback_ask_get",
            {"the_newest_twenty_comments_are_shown_and_the_rest_named",
             t_the_newest_twenty_comments_are_shown_and_the_rest_named},
            {"comments_from_counts_back_from_the_given_comment", t_comments_from_counts_back_from_the_given_comment},
            {"comments_from_on_a_request_without_comments_accepts_only_one",
             t_comments_from_on_a_request_without_comments_accepts_only_one},
            {"only_the_comments_of_the_request_count", t_only_the_comments_of_the_request_count},
            {"comments_from_takes_only_an_integer", t_comments_from_takes_only_an_integer})
