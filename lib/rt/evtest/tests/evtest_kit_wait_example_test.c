#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/rest.h"

static const int64_t ASKED_AT = 1000000;

static evtest_kit kit;
static wait_book before;

static void ask(ctest_t *test, uint64_t ticket) {
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.waiter", REST_WAITER));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, ASKED_AT), EVTEST_OK);
    CHECK_EQ_I64(test, rest_step_note(&kit, WAIT_ASK, ticket, ASKED_AT), EVTEST_OK);
}

static bool settled_as(uint64_t ticket, uint16_t outcome) {
    wait_settled settled = {.ticket = ticket, .value = 0, .outcome = outcome, .reserved = 0, .spare = 0};
    evtest_expect expected = {.kind = WAIT_SETTLED, .len = sizeof settled, .payload = &settled};
    return evtest_only_output(&kit.bench, &expected);
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    ask(test, 7);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, ASKED_AT + 5), EVTEST_OK);
    CHECK(test, settled_as(7, WAIT_UNKNOWN));
    CHECK_EQ_U64(test, rest_copies[0].wait.open, 0);
}

static void t_a_wait_with_no_answer_ends_at_its_deadline(ctest_t *test) {
    ask(test, 7);
    CHECK_EQ_I64(test, rest_step_note(&kit, WAIT_TICK, 1, ASKED_AT + WAIT_SPAN_US - 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_I64(test, rest_step_note(&kit, WAIT_TICK, 2, ASKED_AT + WAIT_SPAN_US), EVTEST_OK);
    CHECK(test, settled_as(7, WAIT_NO_ANSWER));
    CHECK_EQ_U64(test, rest_copies[0].wait.open, 0);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    ask(test, 7);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, ASKED_AT + 5), EVTEST_OK);
    memcpy(&before, &rest_copies[0].wait, sizeof before);
    CHECK_EQ_I64(test, rest_step_answer(&kit, 7, 99, ASKED_AT + 6), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_MEM(test, &rest_copies[0].wait, sizeof before, &before, sizeof before);
}

CTEST_SUITE("kit_wait_example",
            {"a_wait_open_at_a_restart_is_settled", t_a_wait_open_at_a_restart_is_settled},
            {"a_wait_with_no_answer_ends_at_its_deadline", t_a_wait_with_no_answer_ends_at_its_deadline},
            {"an_answer_after_the_wait_ended_changes_nothing", t_an_answer_after_the_wait_ended_changes_nothing})
