#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum { PAIR_FLOOR = 104704, PAIR_STEP_MARK = 171336, PAIR_PUSH_MARK = 183624 };

static void open_pair(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
}

static void leave_free(ctest_t *test, uint64_t free_bytes) {
    simfs_fault_t limit = {.kind = SIMFS_FAULT_NO_SPACE, .arg = kit_file_size() + free_bytes};
    CHECK(test, simfs_fault(&kit_fs, &limit));
}

static void t_push_copies_the_input_and_numbers_it_only_when_its_step_starts(ctest_t *test) {
    open_pair(test);
    CHECK_EQ_I64(test, kit_ask(5, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 1);
    CHECK_EQ_U64(test, evhost_next_seq(&kit_host, FRONT), 2);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, evhost_next_seq(&kit_host, FRONT), 3);
    CHECK_EQ_U64(test, pair_front_state()->ask_sum, 5);
}

static void t_push_before_open_and_after_close_is_not_open(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_NOT_OPEN);
    open_pair(test);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_NOT_OPEN);
}

static void t_push_refuses_null_unknown_system_and_null_payload_with_arg(ctest_t *test) {
    pair_note note = {.value = 1};
    evhost_input input = kit_input(2, WORK_JOB, &note, sizeof note);
    open_pair(test);
    CHECK_EQ_I64(test, evhost_push(NULL, &input), EVHOST_ARG);
    CHECK_EQ_I64(test, evhost_push(&kit_host, NULL), EVHOST_ARG);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_ARG);
    input = kit_input(BACK, WORK_JOB, NULL, sizeof note);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_ARG);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[BACK]), 0);
}

static void t_push_refuses_a_kind_that_is_not_an_input(ctest_t *test) {
    pair_note note = {.value = 1};
    ev_started started = {.starts = 1};
    evhost_input input = kit_input(FRONT, DESK_REPLY, &note, sizeof note);
    open_pair(test);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_NOT_INPUT);
    input = kit_input(FRONT, EV_KIND_STARTED, &started, sizeof started);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_NOT_INPUT);
    input = kit_input(FRONT, WORK_DONE + 100, &note, sizeof note);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_NOT_INPUT);
}

static void t_push_refuses_a_bad_layout_or_value_with_invalid(ctest_t *test) {
    pair_note note = {.value = 1};
    evhost_input input = kit_input(FRONT, DESK_ASK, &note, sizeof note);
    open_pair(test);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_INVALID);
    CHECK_EQ_I64(test, kit_ask(1, ACT_HIGH + 1), EVHOST_INVALID);
    CHECK_EQ_I64(test, kit_ask(1, ACT_HIGH), EVHOST_OK);
}

static void t_push_is_full_by_count_and_changes_nothing(ctest_t *test) {
    open_pair(test);
    for (uint64_t value = 0; value < FRONT_INBOX_INPUTS; value++) CHECK_EQ_I64(test, kit_ask(value, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(99, ACT_QUIET), EVHOST_FULL);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), FRONT_INBOX_INPUTS);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(99, ACT_QUIET), EVHOST_OK);
}

static void t_push_is_full_below_the_push_mark_after_the_checks(ctest_t *test) {
    pair_note note = {.value = 1};
    evhost_input input = kit_input(FRONT, DESK_REPLY, &note, sizeof note);
    open_pair(test);
    CHECK_EQ_U64(test, kit_host.push_mark, PAIR_PUSH_MARK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_OK);
    leave_free(test, PAIR_PUSH_MARK - 1);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(2, ACT_QUIET), EVHOST_FULL);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_NOT_INPUT);
    CHECK_EQ_I64(test, kit_ask(2, ACT_HIGH + 1), EVHOST_INVALID);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 0);
    leave_free(test, PAIR_PUSH_MARK + 4096);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
    CHECK_EQ_I64(test, kit_ask(2, ACT_QUIET), EVHOST_OK);
}

static void t_push_inside_deliver_is_allowed(ctest_t *test) {
    open_pair(test);
    kit_outlet.push_unknown = true;
    CHECK_EQ_I64(test, kit_ask(3, ACT_EFFECT), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    evhost_close(&kit_host);
    kit_clear_outlet();
    kit_outlet.push_unknown = true;
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_OK);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 1);
}

CTEST_SUITE("evhost_push",
            {"push_copies_the_input_and_numbers_it_only_when_its_step_starts",
             t_push_copies_the_input_and_numbers_it_only_when_its_step_starts},
            {"push_before_open_and_after_close_is_not_open", t_push_before_open_and_after_close_is_not_open},
            {"push_refuses_null_unknown_system_and_null_payload_with_arg",
             t_push_refuses_null_unknown_system_and_null_payload_with_arg},
            {"push_refuses_a_kind_that_is_not_an_input", t_push_refuses_a_kind_that_is_not_an_input},
            {"push_refuses_a_bad_layout_or_value_with_invalid", t_push_refuses_a_bad_layout_or_value_with_invalid},
            {"push_is_full_by_count_and_changes_nothing", t_push_is_full_by_count_and_changes_nothing},
            {"push_is_full_below_the_push_mark_after_the_checks",
             t_push_is_full_below_the_push_mark_after_the_checks},
            {"push_inside_deliver_is_allowed", t_push_inside_deliver_is_allowed})
