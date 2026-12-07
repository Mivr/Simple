#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

static bool one_reply_for(uint16_t tool, uint8_t outcome, uint8_t reason) {
    feedback_answered answered = feedback_view_bench_answered(tool, outcome, 1);
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    answered.reason = reason;
    if (feedback_view_bench_deliver(&answered, "x", true) != EVTEST_OK) return false;
    if (evtest_output_count(&view_bench_kit()->bench) != 1u) return false;
    if (!evtest_output(&view_bench_kit()->bench, 0, &head, &payload) || head.kind != FEEDBACK_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.conn == 0x1122334455667788u && fixed.overflow == 0u && fixed.bytes == head.len - CALL_REPLY_BYTES;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, view_bench_standard_pair());
    for (uint16_t tool = 0; tool <= FEEDBACK_TOOL_COUNT; tool++) {
        for (uint8_t outcome = 0; outcome <= FEEDBACK_OUTCOME_BAD_ARGUMENTS + 1u; outcome++) {
            CHECK(test, one_reply_for(tool, outcome, 0));
        }
    }
}

static void t_every_refusal_reason_gets_one_reply(ctest_t *test) {
    CHECK(test, view_bench_standard_pair());
    for (uint32_t reason = 0; reason <= UINT8_MAX; reason++) {
        CHECK(test, one_reply_for(FEEDBACK_TOOL_SET_REQUEST_STATUS, FEEDBACK_OUTCOME_REFUSED, (uint8_t)reason));
    }
}

static void t_changed_and_read_answers_are_not_errors(ctest_t *test) {
    feedback_answered changed = feedback_view_bench_answered(FEEDBACK_TOOL_WITHDRAW_REQUEST, FEEDBACK_OUTCOME_CHANGED, 1);
    feedback_answered list = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    feedback_answered get = view_bench_get(2, 0);
    bool is_error = true;
    CHECK(test, view_bench_standard_pair());
    CHECK(test, feedback_view_bench_shows(&changed, &is_error) && !is_error);
    CHECK(test, feedback_view_bench_shows(&list, &is_error) && !is_error);
    CHECK(test, feedback_view_bench_shows(&get, &is_error) && !is_error);
}

static void t_a_stored_answer_is_replied_to_as_a_live_one(ctest_t *test) {
    feedback_answered list = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    view_bench_reply reply = {.is_error = false, .text = "0 requests match status=any kind=any author=anyone.\n"};
    CHECK(test, view_bench_standard());
    CHECK(test, feedback_view_bench_deliver(&list, "", true) == EVTEST_OK);
    CHECK(test, feedback_view_bench_reply_is(&list, "", &reply));
}

static void t_the_module_reads_two_selectors_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, feedback_view_module.read_count, 2u);
    CHECK_EQ_U64(test, feedback_view_module.handler_count, 1u);
    CHECK_EQ_U64(test, feedback_view_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, feedback_view_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, feedback_view_module.handlers[0].kind, FEEDBACK_ANSWERED);
    CHECK_EQ_U64(test, feedback_view_module.handlers[0].emits[0].kind, FEEDBACK_CALL_REPLY);
    CHECK_EQ_U64(test, feedback_view_module.state_bytes, 0u);
    CHECK_EQ_U64(test, feedback_view_module.scratch_bytes, 0u);
    CHECK_EQ_U64(test, feedback_view_module.selector_count, 0u);
}

CTEST_SUITE("feedback_view_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"every_refusal_reason_gets_one_reply", t_every_refusal_reason_gets_one_reply},
            {"changed_and_read_answers_are_not_errors", t_changed_and_read_answers_are_not_errors},
            {"a_stored_answer_is_replied_to_as_a_live_one", t_a_stored_answer_is_replied_to_as_a_live_one},
            {"the_module_reads_two_selectors_and_emits_one_kind", t_the_module_reads_two_selectors_and_emits_one_kind})
