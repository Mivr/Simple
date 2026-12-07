#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"

static char text[FEEDBACK_COMMENT_MAX + 2];

static bool start(void) {
    return requests_bench_open() && bench_seed_request(BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Lamps", "Dim.") == 1;
}

static bool comment_refused(uint32_t person, uint32_t request, const char *said, uint8_t reason) {
    bench_refusal refusal = {.command = FEEDBACK_COMMAND_COMMENT, .reason = reason, .subject = request,
                             .tool = FEEDBACK_TOOL_COMMENT_ON_REQUEST,
                             .field = reason == FEEDBACK_REJECT_BAD_TEXT ? FEEDBACK_FIELD_COMMENT : FEEDBACK_FIELD_NONE};
    if (bench_comment_request(person, request, said) != EVTEST_OK) return false;
    return bench_refused_as(&refusal);
}

static bool comments_full(void) {
    memcpy(bench_image(), requests_bench_book(), sizeof *requests_bench_book());
    bench_image()->n_comments = FEEDBACK_COMMENTS_CAP;
    return bench_preset_image();
}

static void t_comment_emits_commented_with_the_next_id(ctest_t *test) {
    feedback_commented commented = {.comment = 2, .request = 1, .author = BENCH_TEO, .text_bytes = FEEDBACK_COMMENT_MAX};
    memset(text, 'c', FEEDBACK_COMMENT_MAX);
    CHECK(test, start());
    CHECK_EQ_U64(test, bench_seed_comment(1, BENCH_MIRA, "First."), 1);
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, text), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_COMMENTED));
    CHECK_EQ_MEM(test, bench_payload(0), sizeof commented, &commented, sizeof commented);
    CHECK_EQ_MEM(test, bench_payload(0) + sizeof commented, FEEDBACK_COMMENT_MAX, text, FEEDBACK_COMMENT_MAX);
    CHECK(test, bench_changed_as(FEEDBACK_TOOL_COMMENT_ON_REQUEST, 1));
    CHECK_EQ_U64(test, requests_bench_book()->n_comments, 2);
}

static void t_comment_malformed(ctest_t *test) {
    CHECK(test, start());
    bench_set_time(0);
    CHECK(test, comment_refused(BENCH_TEO, 1, "abcd", FEEDBACK_REJECT_MALFORMED));
    bench_set_time(INT64_MIN);
    CHECK(test, comment_refused(BENCH_TEO, 1, "abcd", FEEDBACK_REJECT_MALFORMED));
}

static void t_comment_nobody(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, comment_refused(0, 1, "abcd", FEEDBACK_REJECT_NOBODY));
}

static void t_comment_unknown(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, comment_refused(BENCH_TEO, 2, "abcd", FEEDBACK_REJECT_UNKNOWN));
    CHECK(test, comment_refused(BENCH_TEO, 0, "abcd", FEEDBACK_REJECT_UNKNOWN));
}

static void t_comment_bad_length(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, comment_refused(BENCH_TEO, 1, "", FEEDBACK_REJECT_BAD_LENGTH));
}

static void t_comment_comments_full(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, comments_full());
    CHECK(test, comment_refused(BENCH_TEO, 1, "abcd", FEEDBACK_REJECT_COMMENTS_FULL));
}

static void t_comment_checks_run_in_the_listed_order(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, comments_full());
    bench_set_time(0);
    CHECK(test, comment_refused(0, 2, "", FEEDBACK_REJECT_MALFORMED));
    bench_set_time(bench_seconds(BENCH_NOW));
    CHECK(test, comment_refused(0, 2, "", FEEDBACK_REJECT_NOBODY));
    CHECK(test, comment_refused(BENCH_TEO, 2, "", FEEDBACK_REJECT_UNKNOWN));
    CHECK(test, comment_refused(BENCH_TEO, 1, "", FEEDBACK_REJECT_BAD_LENGTH));
    CHECK(test, comment_refused(BENCH_TEO, 1, "a\x01", FEEDBACK_REJECT_COMMENTS_FULL));
}

static void t_comment_bad_text(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, comment_refused(BENCH_TEO, 1, "ab\x7f", FEEDBACK_REJECT_BAD_TEXT));
    CHECK(test, comment_refused(BENCH_TEO, 1, "a\r\nb", FEEDBACK_REJECT_BAD_TEXT));
    CHECK(test, comment_refused(BENCH_TEO, 1, "overlong \xc0\xaf", FEEDBACK_REJECT_BAD_TEXT));
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, "tab\there\nand \xd0\x9d"), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_COMMENTED));
    CHECK(test, requests_bench_text_is(requests_comment_text(requests_bench_book(), &requests_bench_book()->comment[0]), "tab\there\nand \xd0\x9d"));
}

static void t_a_comment_is_complete_with_its_text(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_I64(test, bench_comment_request(BENCH_TEO, 1, "Agreed"), EVTEST_OK);
    CHECK(test, requests_comment_complete(&requests_bench_book()->comment[0]));
    CHECK(test, requests_bench_text_is(requests_comment_text(requests_bench_book(), &requests_bench_book()->comment[0]), "Agreed"));
    CHECK_EQ_U64(test, requests_get(requests_bench_book(), 1)->n_comments, 1);
}

CTEST_SUITE("requests_comment",
            {"comment_emits_commented_with_the_next_id", t_comment_emits_commented_with_the_next_id},
            {"comment_malformed", t_comment_malformed},
            {"comment_nobody", t_comment_nobody},
            {"comment_unknown", t_comment_unknown},
            {"comment_bad_length", t_comment_bad_length},
            {"comment_comments_full", t_comment_comments_full},
            {"comment_checks_run_in_the_listed_order", t_comment_checks_run_in_the_listed_order},
            {"comment_bad_text", t_comment_bad_text},
            {"part_for_a_comment_completes_the_comment", t_a_comment_is_complete_with_its_text})
