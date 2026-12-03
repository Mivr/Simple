#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

static exit_outcome outcomes[EXIT_ASKS];
static exit_states host_states;
static counter_totals totals;

static bool outcome_occurs(uint16_t outcome) {
    for (uint32_t index = 0; index < EXIT_ASKS; index++) {
        if (outcomes[index].outcome == outcome) return true;
    }
    return false;
}

static uint32_t delivered_outcomes(uint16_t outcome) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        if (exit_outlet.seen[index].kind == DESK_ANSWER && exit_outlet.seen[index].outcome == outcome) found++;
    }
    return found;
}

static uint16_t first_outcome(uint32_t request) {
    for (uint32_t index = 0; index < EXIT_ASKS; index++) {
        if (exit_scenario[index].request == request) return outcomes[index].outcome;
    }
    return 0;
}

static void check_book_marks(ctest_t *test) {
    for (uint32_t request = 0; request < 61u; request++) {
        uint64_t bit = (uint64_t)1 << (request % 64u);
        bool forwarded = (host_states.book.forwarded[request / 64u] & bit) != 0;
        CHECK(test, forwarded == (first_outcome(request) != DESK_OUTCOME_REJECTED));
        CHECK(test, (host_states.book.answered[request / 64u] & bit) != 0);
    }
}

static void t_demo_run_answers_every_ask(ctest_t *test) {
    exit_answer_check answers;
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    CHECK(test, count != EXIT_NOT_FOUND);
    exit_model_outcomes(exit_scenario, EXIT_ASKS, outcomes, &totals);
    exit_check_answers(count, &answers);
    CHECK_EQ_U64(test, answers.asks, EXIT_ASKS);
    CHECK_EQ_U64(test, answers.answers, EXIT_ASKS);
    CHECK_EQ_U64(test, answers.not_once, 0);
    CHECK_EQ_U64(test, answers.undelivered, 0);
    CHECK_EQ_U64(test, answers.orphans, 0);
    CHECK_EQ_U64(test, exit_check_outcomes(count, outcomes, EXIT_ASKS), 0);
    for (uint16_t outcome = DESK_OUTCOME_ADDED; outcome <= DESK_OUTCOME_DUPLICATE; outcome++) {
        CHECK(test, outcome_occurs(outcome));
        CHECK(test, delivered_outcomes(outcome) > 0);
    }
    CHECK(test, !outcome_occurs(DESK_OUTCOME_OTHER));
    CHECK_EQ_U64(test, delivered_outcomes(DESK_OUTCOME_OTHER), 0);
    CHECK(test, exit_host_states(&exit_host, &host_states));
    CHECK_EQ_U64(test, host_states.book.waiting, 0);
    CHECK_EQ_MEM(test, &host_states.totals, sizeof totals, &totals, sizeof totals);
    check_book_marks(test);
}

static void t_demo_run_answer_missing_from_the_file_is_caught(ctest_t *test) {
    exit_answer_check answers;
    uint32_t count;
    uint32_t dropped = 0;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    for (uint32_t index = 0; index < count && dropped == 0; index++) {
        if (exit_records[index].kind != DESK_ANSWER || exit_records[index].system != DEMO_KIOSK) continue;
        exit_records[index].kind = DESK_WAITING;
        dropped = index;
    }
    CHECK(test, dropped > 0);
    exit_check_answers(count, &answers);
    CHECK_EQ_U64(test, answers.not_once, 1);
    CHECK_EQ_U64(test, answers.undelivered, 1);
}

static void t_demo_run_wrong_total_is_caught(ctest_t *test) {
    exit_answer_check answers;
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    exit_model_outcomes(exit_scenario, EXIT_ASKS, outcomes, &totals);
    exit_check_answers(count, &answers);
    CHECK_EQ_U64(test, exit_check_outcomes(count, outcomes, EXIT_ASKS), 0);
    outcomes[0].total += 1;
    CHECK_EQ_U64(test, exit_check_outcomes(count, outcomes, EXIT_ASKS), 1);
}

CTEST_SUITE("demo_run", {"demo_run_answers_every_ask", t_demo_run_answers_every_ask},
            {"demo_run_answer_missing_from_the_file_is_caught", t_demo_run_answer_missing_from_the_file_is_caught},
            {"demo_run_wrong_total_is_caught", t_demo_run_wrong_total_is_caught})
