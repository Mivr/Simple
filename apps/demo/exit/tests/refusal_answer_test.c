#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "apps/demo/exit/variant/variant.h"

static exit_states inside;
static exit_states folded;

static uint32_t kiosk_refusal(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->system == DEMO_KIOSK && record->type == RAWFILE_RECEIVED && record->kind == EV_KIND_STEP_REFUSED) {
            return index;
        }
    }
    return EXIT_NOT_FOUND;
}

static uint32_t answers_of(uint32_t count, uint32_t request, uint32_t *last) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->system != DEMO_KIOSK || record->kind != DESK_ANSWER) continue;
        if (exit_answer_payload(record).request != request) continue;
        found++;
        *last = index;
    }
    return found;
}

static void expect_answer(ctest_t *test, uint32_t count, uint32_t request, uint16_t outcome) {
    uint32_t answer = EXIT_NOT_FOUND;
    CHECK_EQ_U64(test, answers_of(count, request, &answer), 1);
    if (answer == EXIT_NOT_FOUND) return;
    CHECK_EQ_U64(test, exit_answer_payload(&exit_records[answer]).outcome, outcome);
    CHECK_EQ_U64(test, exit_records[answer].type, RAWFILE_EVENT);
    CHECK_EQ_U64(test, exit_deliveries_of(DEMO_KIOSK, exit_records[answer].seq, NULL), 1);
}

static void expect_answer_to_the_refusal(ctest_t *test, uint32_t count, uint32_t refusal) {
    uint32_t answer = EXIT_NOT_FOUND;
    desk_answer payload;
    CHECK_EQ_U64(test, answers_of(count, 1, &answer), 1);
    if (answer == EXIT_NOT_FOUND || refusal == EXIT_NOT_FOUND) return;
    payload = exit_answer_payload(&exit_records[answer]);
    CHECK_EQ_U64(test, payload.outcome, DESK_OUTCOME_OTHER);
    CHECK_EQ_I64(test, payload.total, 0);
    CHECK_EQ_U64(test, payload.counter, 0);
    CHECK_EQ_U64(test, exit_records[answer].cause, exit_records[refusal].seq);
    CHECK_EQ_U64(test, exit_deliveries_of(DEMO_KIOSK, exit_records[answer].seq, NULL), 1);
}

static void t_a_refusal_in_tally_is_answered_by_the_desk(ctest_t *test) {
    demo_load_ask asks[3] = {exit_ask_of(0, 1, 5), exit_ask_of(1, VARIANT_REFUSING_COUNTER, 5), exit_ask_of(2, 2, 5)};
    evreplay_report report;
    uint32_t count;
    uint32_t refusal;
    exit_reset();
    CHECK_EQ_I64(test, exit_open_app(&variant_undeclared_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, exit_push_all(asks, 3), 3);
    CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    CHECK(test, exit_host_states(&exit_host, &inside));
    evhost_close(&exit_host);
    count = exit_walk();
    refusal = kiosk_refusal(count);
    CHECK(test, refusal != EXIT_NOT_FOUND);
    CHECK_EQ_U64(test, exit_count_kind(count, DEMO_TALLY, EV_KIND_STEP_REFUSED), 1);
    expect_answer_to_the_refusal(test, count, refusal);
    expect_answer(test, count, 0, DESK_OUTCOME_ADDED);
    expect_answer(test, count, 2, DESK_OUTCOME_ADDED);
    exit_fold(count, &folded);
    CHECK_EQ_U64(test, exit_states_differ(&inside, &folded), 0);
    CHECK_EQ_U64(test, inside.book.waiting, 0);
    CHECK_EQ_I64(test, exit_replay(&variant_undeclared_application, false, &report), EVREPLAY_SAME);
}

CTEST_SUITE("refusal_answer",
            {"a_refusal_in_tally_is_answered_by_the_desk", t_a_refusal_in_tally_is_answered_by_the_desk})
