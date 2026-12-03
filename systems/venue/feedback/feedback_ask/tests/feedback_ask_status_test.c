#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

static const char note_too_long[] = "note is too long: 49 bytes, the limit is 48 bytes of UTF-8 (a Latin letter, digit or "
                                    "space is 1 byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 "
                                    "bytes\n";

static feedback_set_status changed;
static ask_bench_request status_request = {.kind = FEEDBACK_SET_STATUS, .fixed = &changed,
                                           .fixed_bytes = sizeof changed};

static bool opened(void) {
    return ask_bench_reset() && ask_bench_seed(ASK_BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Export sales by weekday") == 1u &&
           ask_bench_seed(ASK_BENCH_TEO, FEEDBACK_KIND_BUG, "Lights stay on") == 2u;
}

static const char *const request_names[] = {"R-0", "R-1", "R-2", "R-3"};

static const char *status_arguments(uint32_t request, const char *status, const char *duplicate_of) {
    const char *arguments = ask_bench_join(ask_bench_join("{\"id\":\"", request_names[request % 4u]), "\"");
    if (status != NULL) arguments = ask_bench_join(ask_bench_join(arguments, ",\"status\":"), ask_bench_quoted(status));
    if (duplicate_of != NULL) {
        arguments = ask_bench_join(ask_bench_join(arguments, ",\"duplicate_of\":"), ask_bench_quoted(duplicate_of));
    }
    return ask_bench_join(arguments, "}");
}

static bool sent_as(uint16_t tool, const char *arguments, const feedback_set_status *expected, const char *note) {
    changed = *expected;
    changed.note_bytes = (uint16_t)strlen(note);
    status_request.tail = note;
    return ask_bench_request_is(tool, arguments, &status_request);
}

static bool withdrawn(uint32_t request, const char *arguments, const char *note) {
    feedback_set_status expected = {.request = request, .status = FEEDBACK_STATUS_WITHDRAWN};
    return sent_as(FEEDBACK_TOOL_WITHDRAW_REQUEST, arguments, &expected, note);
}

static bool moved(uint32_t request, const char *word, uint8_t status, uint32_t duplicate_of) {
    feedback_set_status expected = {.request = request, .status = status, .duplicate_of = duplicate_of};
    const char *named = duplicate_of == 0u ? NULL : request_names[duplicate_of % 4u];
    return sent_as(FEEDBACK_TOOL_SET_REQUEST_STATUS, status_arguments(request, word, named), &expected, "");
}

static void t_the_author_withdraws_an_open_request(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, withdrawn(1, "{\"id\":\"R-1\",\"note\":\"found another way\"}", "found another way"));
}

static void t_only_the_author_can_withdraw(ctest_t *test) {
    CHECK(test, opened());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, withdrawn(1, "{\"id\":\"R-1\"}", ""));
}

static void t_a_finished_request_cannot_be_withdrawn(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, ask_bench_seed_status(2, FEEDBACK_STATUS_DONE, 0));
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, withdrawn(2, "{\"id\":\"R-2\"}", ""));
}

static void t_withdrawing_twice_is_already_withdrawn(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, ask_bench_seed_status(1, FEEDBACK_STATUS_WITHDRAWN, 0));
    CHECK(test, withdrawn(1, "{\"id\":\"R-1\"}", ""));
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, withdrawn(1, "{\"id\":\"R-1\"}", ""));
}

static void t_only_the_author_reopens_a_withdrawn_request(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, ask_bench_seed_status(1, FEEDBACK_STATUS_WITHDRAWN, 0));
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, moved(1, "planned", FEEDBACK_STATUS_PLANNED, 0));
    ask_bench_as(ASK_BENCH_MIRA);
    CHECK(test, moved(1, "planned", FEEDBACK_STATUS_PLANNED, 0));
}

static void t_the_same_status_again_is_refused(ctest_t *test) {
    CHECK(test, opened());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, moved(2, "Reported", FEEDBACK_STATUS_NEW, 0));
}

static void t_a_duplicate_names_another_original_or_is_refused_as_the_same(ctest_t *test) {
    feedback_set_status expected = {.request = 3, .status = FEEDBACK_STATUS_DUPLICATE, .duplicate_of = 1};
    CHECK(test, opened());
    CHECK(test, ask_bench_seed(ASK_BENCH_DARA, FEEDBACK_KIND_FEATURE, "Sales per weekday") == 3u);
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, moved(3, "duplicate", FEEDBACK_STATUS_DUPLICATE, 1));
    CHECK(test, sent_as(FEEDBACK_TOOL_SET_REQUEST_STATUS, status_arguments(3, "duplicate", "1"), &expected, ""));
    CHECK(test, moved(3, "duplicate", FEEDBACK_STATUS_DUPLICATE, 2));
}

static void t_a_duplicate_of_a_duplicate_names_the_original(ctest_t *test) {
    feedback_set_status expected = {.request = 2, .status = FEEDBACK_STATUS_DUPLICATE, .duplicate_of = 3};
    CHECK(test, opened());
    CHECK(test, ask_bench_seed(ASK_BENCH_DARA, FEEDBACK_KIND_FEATURE, "Sales per weekday") == 3u);
    CHECK(test, ask_bench_seed_status(3, FEEDBACK_STATUS_DUPLICATE, 1));
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, sent_as(FEEDBACK_TOOL_SET_REQUEST_STATUS, status_arguments(2, "duplicate", "R-3"), &expected, ""));
}

static void t_every_status_may_follow_every_other_by_anyone(ctest_t *test) {
    static const char *const words[] = {"idea", "reported", "accepted", "confirmed", "planned", "in_progress",
                                        "implemented", "fixed", "declined"};
    static const uint8_t statuses[] = {1, 1, 2, 2, 3, 4, 5, 5, 6};
    CHECK(test, opened());
    for (uint32_t person = ASK_BENCH_MIRA; person <= ASK_BENCH_DARA; person++) {
        ask_bench_as(person);
        for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
            CHECK(test, moved(1 + person % 2u, words[index], statuses[index], 0));
        }
        CHECK(test, moved(1 + person % 2u, "duplicate", FEEDBACK_STATUS_DUPLICATE, 2 - person % 2u));
    }
}

static void t_a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not(ctest_t *test) {
    const char *note = ask_bench_repeat("н", FEEDBACK_NOTE_MAX / 2);
    const char *longer = ask_bench_quoted(ask_bench_repeat("n", FEEDBACK_NOTE_MAX + 1));
    feedback_set_status expected = {.request = 1, .status = FEEDBACK_STATUS_DECLINED};
    CHECK(test, opened());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, sent_as(FEEDBACK_TOOL_SET_REQUEST_STATUS,
                        ask_bench_join(ask_bench_join("{\"id\":1,\"status\":\"declined\",\"note\":", ask_bench_quoted(note)),
                                       "}"),
                        &expected, note));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_SET_REQUEST_STATUS,
                                  ask_bench_join(ask_bench_join("{\"id\":1,\"status\":\"planned\",\"note\":", longer), "}"),
                                  note_too_long));
    CHECK(test, ask_bench_refused(FEEDBACK_TOOL_WITHDRAW_REQUEST,
                                  ask_bench_join(ask_bench_join("{\"id\":2,\"note\":", longer), "}"), note_too_long));
}

CTEST_SUITE("feedback_ask_status", {"the_author_withdraws_an_open_request", t_the_author_withdraws_an_open_request},
            {"only_the_author_can_withdraw", t_only_the_author_can_withdraw},
            {"a_finished_request_cannot_be_withdrawn", t_a_finished_request_cannot_be_withdrawn},
            {"withdrawing_twice_is_already_withdrawn", t_withdrawing_twice_is_already_withdrawn},
            {"only_the_author_reopens_a_withdrawn_request", t_only_the_author_reopens_a_withdrawn_request},
            {"the_same_status_again_is_refused", t_the_same_status_again_is_refused},
            {"a_duplicate_names_another_original_or_is_refused_as_the_same",
             t_a_duplicate_names_another_original_or_is_refused_as_the_same},
            {"a_duplicate_of_a_duplicate_names_the_original", t_a_duplicate_of_a_duplicate_names_the_original},
            {"every_status_may_follow_every_other_by_anyone", t_every_status_may_follow_every_other_by_anyone},
            {"a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not",
             t_a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not})
