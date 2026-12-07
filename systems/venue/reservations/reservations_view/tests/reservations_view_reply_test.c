#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

enum { HISTORY_RUN = RESERVATIONS_VIEW_HISTORY_CAP + 4 };

static bool one_reply_for(uint16_t tool, uint8_t outcome, uint8_t reason) {
    reservations_answered answered = reserve_view_bench_answered(tool, outcome, 1);
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    answered.reason = reason;
    if (view_bench_deliver(&answered, "x", true) != EVTEST_OK) return false;
    if (evtest_output_count(reserve_view_bench_get()) != 1u) return false;
    if (!evtest_output(reserve_view_bench_get(), 0, &head, &payload) || head.kind != RESERVATIONS_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.conn == 0x1122334455667788u && fixed.overflow == 0u && fixed.bytes == head.len - CALL_REPLY_BYTES;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    for (uint16_t tool = 0; tool <= RESERVATIONS_TOOL_COUNT; tool++) {
        for (uint8_t outcome = 0; outcome <= RESERVATIONS_OUTCOME_BAD_ARGUMENTS + 1u; outcome++) {
            CHECK(test, one_reply_for(tool, outcome, 8));
        }
    }
}

static void t_every_refusal_reason_gets_one_reply(ctest_t *test) {
    CHECK(test, reserve_view_bench_seed_pair());
    for (uint32_t reason = 0; reason <= UINT8_MAX; reason++) {
        CHECK(test, one_reply_for(RESERVATIONS_TOOL_UPDATE, RESERVATIONS_OUTCOME_REFUSED, (uint8_t)reason));
    }
}

static void t_reads_and_requests_are_not_errors_and_refusals_are(ctest_t *test) {
    reservations_answered requested = view_bench_requested(RESERVATIONS_TOOL_UPDATE, 1, 1);
    reservations_answered refused = view_bench_refused(RESERVATIONS_TOOL_UPDATE, 1, RESERVATIONS_REJECT_FULL);
    reservations_answered get = reserve_view_bench_answered(RESERVATIONS_TOOL_GET, RESERVATIONS_OUTCOME_READ, 1);
    bool is_error = true;
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, view_bench_shows(&requested, &is_error));
    CHECK(test, !is_error);
    CHECK(test, view_bench_shows(&get, &is_error));
    CHECK(test, !is_error);
    CHECK(test, view_bench_shows(&refused, &is_error));
    CHECK(test, is_error);
}

static void t_the_module_reads_three_selectors_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, reservations_view_module.read_count, 3u);
    CHECK_EQ_U64(test, reservations_view_module.handler_count, 1u);
    CHECK_EQ_U64(test, reservations_view_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, reservations_view_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, reservations_view_module.state_bytes, 0u);
    CHECK_EQ_U64(test, reservations_view_module.selector_count, 0u);
    CHECK_EQ_U64(test, reservations_view_module.scratch_bytes, sizeof(reservations_view_scratch));
    CHECK_EQ_U64(test, reservations_view_module.handlers[0].kind, RESERVATIONS_ANSWERED);
}

static bool heavy_record(void) {
    view_bench_row big = view_bench_ana();
    big.text[0] = reserve_view_bench_repeat("\xD0\xAF", RESERVATIONS_NAME_MAX / 2);
    big.text[2] = reserve_view_bench_repeat("e", RESERVATIONS_EMAIL_MAX);
    big.text[3] = reserve_view_bench_repeat("\xD0\x96", RESERVATIONS_NOTES_MAX / 2);
    return reserve_view_bench_standard() && view_bench_put(&big);
}

static void t_a_full_answer_never_passes_the_budget(ctest_t *test) {
    const char *reason = reserve_view_bench_repeat("r", RESERVATIONS_OUTCOME_REASON_BYTES);
    CHECK(test, heavy_record());
    for (uint32_t index = 0; index < HISTORY_RUN; index++) {
        view_bench_change change = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_PARTY, VB_MIRA);
        change.party = index % 2 ? 2 : 3;
        CHECK_EQ_U64(test, view_bench_request(&change), index + 1);
        CHECK(test, view_bench_fail(index + 1, reason));
    }
    CHECK(test, view_bench_get_of(1));
    CHECK(test, strlen(view_bench_text()) <= RESERVATIONS_VIEW_TEXT_BUDGET);
    CHECK(test, view_bench_has("4 older not shown.\n"));
}

CTEST_SUITE("reservations_view_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"every_refusal_reason_gets_one_reply", t_every_refusal_reason_gets_one_reply},
            {"reads_and_requests_are_not_errors_and_refusals_are", t_reads_and_requests_are_not_errors_and_refusals_are},
            {"the_module_reads_three_selectors_and_emits_one_kind", t_the_module_reads_three_selectors_and_emits_one_kind},
            {"a_full_answer_never_passes_the_budget", t_a_full_answer_never_passes_the_budget})
