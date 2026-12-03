#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

static const char status_text[] = "status must be open or one of idea, reported, accepted, confirmed, planned, "
                                  "in_progress, implemented, fixed, declined, duplicate, withdrawn\n";

static bool three_requests(void) {
    return ask_bench_reset() && ask_bench_seed(ASK_BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Remind me of my shifts") == 1u &&
           ask_bench_seed(ASK_BENCH_TEO, FEEDBACK_KIND_BUG, "Calendar shows last week's party") == 2u &&
           ask_bench_seed(ASK_BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Export sales by weekday") == 3u;
}

static bool listed_as(const char *arguments, uint8_t word, uint8_t kind, uint8_t mine) {
    feedback_answered answered = {.word = word, .kind = kind, .mine = mine};
    return ask_bench_read_is(FEEDBACK_TOOL_LIST_REQUESTS, arguments, &answered);
}

static bool bounded(const char *arguments, const char *highest) {
    const char *text = ask_bench_join(ask_bench_join("offset must be an integer from 0 to ", highest), "\n");
    return ask_bench_refused(FEEDBACK_TOOL_LIST_REQUESTS, arguments, text);
}

static void t_an_empty_list_says_zero_requests_match(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, listed_as("{}", FEEDBACK_WORD_ANY, 0, 0));
    CHECK(test, bounded("{\"offset\":1}", "0"));
}

static void t_one_request_matches_in_the_singular(ctest_t *test) {
    CHECK(test, ask_bench_one_request());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, listed_as("{}", FEEDBACK_WORD_ANY, 0, 0));
}

static void t_a_status_word_of_either_kind_filters_both_kinds(ctest_t *test) {
    CHECK(test, three_requests());
    CHECK(test, ask_bench_seed_status(2, FEEDBACK_STATUS_DONE, 0));
    CHECK(test, ask_bench_seed_status(1, FEEDBACK_STATUS_DONE, 0));
    CHECK(test, listed_as("{\"status\":\"Implemented\"}", FEEDBACK_WORD_IMPLEMENTED, 0, 0));
    CHECK(test, bounded("{\"status\":\"Implemented\",\"offset\":2}", "1"));
    CHECK(test, bounded("{\"status\":\"fixed\",\"offset\":2}", "1"));
    CHECK(test, listed_as("{\"status\":\"reported\"}", FEEDBACK_WORD_REPORTED, 0, 0));
    CHECK(test, bounded("{\"status\":\"reported\",\"offset\":1}", "0"));
}

static void t_status_words_ignore_case_and_read_space_and_dash_as_underscore(ctest_t *test) {
    CHECK(test, three_requests());
    CHECK(test, ask_bench_seed_status(3, FEEDBACK_STATUS_IN_PROGRESS, 0));
    CHECK(test, listed_as("{\"status\":\"IN PROGRESS\"}", FEEDBACK_WORD_IN_PROGRESS, 0, 0));
    CHECK(test, listed_as("{\"status\":\"In-Progress\"}", FEEDBACK_WORD_IN_PROGRESS, 0, 0));
    CHECK(test, bounded("{\"status\":\"in_PROGRESS\",\"offset\":1}", "0"));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_LIST_REQUESTS, "{\"status\":\" in_progress\"}", status_text));
}

static void t_open_leaves_out_finished_requests(ctest_t *test) {
    CHECK(test, three_requests());
    CHECK(test, ask_bench_seed_status(2, FEEDBACK_STATUS_DECLINED, 0));
    CHECK(test, listed_as("{\"status\":\"open\",\"kind\":\"Feature\"}", FEEDBACK_WORD_OPEN, FEEDBACK_KIND_FEATURE, 0));
    CHECK(test, bounded("{\"status\":\"open\",\"kind\":\"Feature\",\"offset\":2}", "1"));
    CHECK(test, bounded("{\"status\":\"open\",\"offset\":2}", "1"));
    CHECK(test, bounded("{\"kind\":\"bug\",\"offset\":1}", "0"));
}

static void t_mine_shows_only_the_callers_requests(ctest_t *test) {
    CHECK(test, three_requests());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, listed_as("{\"mine\":true}", FEEDBACK_WORD_ANY, 0, 1));
    CHECK(test, bounded("{\"mine\":true,\"offset\":1}", "0"));
    ask_bench_as(ASK_BENCH_MIRA);
    CHECK(test, bounded("{\"mine\":true,\"offset\":2}", "1"));
    ask_bench_as(ASK_BENCH_DARA);
    CHECK(test, listed_as("{\"mine\":true}", FEEDBACK_WORD_ANY, 0, 1));
    CHECK(test, listed_as("{\"mine\":false,\"kind\":\"bug\",\"status\":\"open\"}", FEEDBACK_WORD_OPEN, FEEDBACK_KIND_BUG,
                          0));
}

static void t_a_page_shows_twenty_and_says_how_many_more_and_which_offset(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_seed_many(45, ASK_BENCH_TEO, FEEDBACK_KIND_FEATURE) == 45u);
    CHECK(test, listed_as("{}", FEEDBACK_WORD_ANY, 0, 0));
}

static void t_the_last_page_has_no_more_line(ctest_t *test) {
    feedback_answered answered = {.position = 40};
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_seed_many(45, ASK_BENCH_TEO, FEEDBACK_KIND_FEATURE) == 45u);
    CHECK(test, ask_bench_read_is(FEEDBACK_TOOL_LIST_REQUESTS, "{\"offset\":40}", &answered));
    answered.position = 44;
    CHECK(test, ask_bench_read_is(FEEDBACK_TOOL_LIST_REQUESTS, "{\"offset\":44}", &answered));
}

static void t_an_offset_past_the_matches_names_the_range(ctest_t *test) {
    feedback_answered answered = {.position = 0};
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_seed_many(45, ASK_BENCH_TEO, FEEDBACK_KIND_FEATURE) == 45u);
    CHECK(test, bounded("{\"offset\":45}", "44"));
    CHECK(test, bounded("{\"offset\":-1}", "44"));
    CHECK(test, bounded("{\"kind\":\"bug\",\"offset\":1}", "0"));
    CHECK(test, ask_bench_read_is(FEEDBACK_TOOL_LIST_REQUESTS, "{\"offset\":-0}", &answered));
}

static void t_a_duplicate_names_its_original(ctest_t *test) {
    CHECK(test, three_requests());
    CHECK(test, ask_bench_seed_status(3, FEEDBACK_STATUS_DUPLICATE, 1));
    CHECK(test, listed_as("{\"status\":\"duplicate\"}", FEEDBACK_WORD_DUPLICATE, 0, 0));
    CHECK(test, bounded("{\"status\":\"duplicate\",\"offset\":1}", "0"));
}

static void t_every_status_word_is_carried_by_its_number(ctest_t *test) {
    static const char *const words[] = {"open", "idea", "reported", "accepted", "confirmed", "planned",
                                        "in_progress", "implemented", "fixed", "declined", "duplicate", "withdrawn"};
    CHECK(test, ask_bench_reset());
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        const char *arguments = ask_bench_join(ask_bench_join("{\"status\":\"", words[index]), "\"}");
        CHECK(test, listed_as(arguments, (uint8_t)(index + 1u), 0, 0));
    }
}

CTEST_SUITE("feedback_ask_list",
            {"an_empty_list_says_zero_requests_match", t_an_empty_list_says_zero_requests_match},
            {"one_request_matches_in_the_singular", t_one_request_matches_in_the_singular},
            {"a_status_word_of_either_kind_filters_both_kinds", t_a_status_word_of_either_kind_filters_both_kinds},
            {"status_words_ignore_case_and_read_space_and_dash_as_underscore",
             t_status_words_ignore_case_and_read_space_and_dash_as_underscore},
            {"open_leaves_out_finished_requests", t_open_leaves_out_finished_requests},
            {"mine_shows_only_the_callers_requests", t_mine_shows_only_the_callers_requests},
            {"a_page_shows_twenty_and_says_how_many_more_and_which_offset",
             t_a_page_shows_twenty_and_says_how_many_more_and_which_offset},
            {"the_last_page_has_no_more_line", t_the_last_page_has_no_more_line},
            {"an_offset_past_the_matches_names_the_range", t_an_offset_past_the_matches_names_the_range},
            {"a_duplicate_names_its_original", t_a_duplicate_names_its_original},
            {"every_status_word_is_carried_by_its_number", t_every_status_word_is_carried_by_its_number})
