#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_view/tests/people_view_bench.h"

static bool one_reply_for(uint16_t tool, uint8_t outcome, uint8_t reason) {
    people_answered answered = people_view_bench_answered(tool, outcome, 1);
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    answered.reason = reason;
    if (people_view_bench_deliver(&answered, "x", true) != EVTEST_OK) return false;
    if (evtest_output_count(people_view_bench_get()) != 1u) return false;
    if (!evtest_output(people_view_bench_get(), 0, &head, &payload) || head.kind != PEOPLE_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.conn == view_bench_conn() && fixed.overflow == 0u && fixed.bytes == head.len - CALL_REPLY_BYTES;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    for (uint16_t tool = 0; tool < PEOPLE_TOOL_COUNT; tool++) {
        for (uint8_t outcome = 0; outcome <= PEOPLE_OUTCOME_BAD_ARGUMENTS + 1u; outcome++) {
            CHECK(test, one_reply_for(tool, outcome, 1));
        }
    }
}

static void t_every_refusal_reason_gets_one_reply(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    for (uint32_t reason = 0; reason <= UINT8_MAX; reason++) {
        CHECK(test, one_reply_for(PEOPLE_TOOL_UPDATE, PEOPLE_OUTCOME_REFUSED, (uint8_t)reason));
    }
}

static void t_changed_answers_are_not_errors(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_UPDATE, PEOPLE_OUTCOME_CHANGED, 1);
    core_str_t text;
    bool is_error = true;
    CHECK(test, view_bench_seed_pair());
    CHECK_EQ_I64(test, people_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, view_bench_rendered(&text, &is_error) && !is_error);
    answered.outcome = PEOPLE_OUTCOME_UNCHANGED;
    CHECK_EQ_I64(test, people_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, view_bench_rendered(&text, &is_error) && !is_error);
}

static void t_a_reply_is_made_for_an_empty_people_list(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    view_bench_reply reply = {.is_error = false, .text = "Active people: 0.\n"};
    CHECK(test, people_view_bench_open());
    CHECK(test, view_bench_reply_is(&answered, "", &reply));
}

static void t_the_module_reads_one_selector_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, people_view_module.read_count, 1u);
    CHECK_EQ_U64(test, people_view_module.handler_count, 1u);
    CHECK_EQ_U64(test, people_view_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, people_view_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, people_view_module.state_bytes, 0u);
    CHECK_EQ_U64(test, people_view_module.selector_count, 0u);
}

CTEST_SUITE("people_view_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"every_refusal_reason_gets_one_reply", t_every_refusal_reason_gets_one_reply},
            {"changed_answers_are_not_errors",
             t_changed_answers_are_not_errors},
            {"a_reply_is_made_for_an_empty_people_list", t_a_reply_is_made_for_an_empty_people_list},
            {"the_module_reads_one_selector_and_emits_one_kind", t_the_module_reads_one_selector_and_emits_one_kind})
