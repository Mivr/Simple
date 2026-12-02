#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum {
    PAIR_FLOOR = 104704,
    PAIR_STEP_MARK = 171336,
    PAIR_PUSH_MARK = 183624,
    DEMO_GROUP_BYTES = 131072,
    DEMO_BLOCK_BYTES = 4096,
    DEMO_RESERVE_BYTES = 65536,
    DEMO_FLOOR = 198880,
    DEMO_STEP_MARK = 338184,
    DEMO_PUSH_MARK = 403720
};

static evhost_config config;

static void leave_free(ctest_t *test, uint64_t free_bytes) {
    simfs_fault_t limit = {.kind = SIMFS_FAULT_NO_SPACE, .arg = kit_file_size() + free_bytes};
    CHECK(test, simfs_fault(&kit_fs, &limit));
}

static void t_space_marks_reproduce_the_demo_figures(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_demo_application);
    config.group_bytes = DEMO_GROUP_BYTES;
    config.block_bytes = DEMO_BLOCK_BYTES;
    config.reserve_bytes = DEMO_RESERVE_BYTES;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kit_host.floor_bytes, DEMO_FLOOR);
    CHECK_EQ_U64(test, kit_host.step_mark, DEMO_STEP_MARK);
    CHECK_EQ_U64(test, kit_host.push_mark, DEMO_PUSH_MARK);
    evhost_close(&kit_host);
    config.reserve_bytes = DEMO_RESERVE_BYTES - 1;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_ARG);
}

static void t_space_marks_follow_the_formula_for_the_pair(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_U64(test, kit_host.floor_bytes, PAIR_FLOOR);
    CHECK_EQ_U64(test, kit_host.step_mark, PAIR_STEP_MARK);
    CHECK_EQ_U64(test, kit_host.push_mark, PAIR_PUSH_MARK);
}

static void t_space_low_below_the_step_mark_with_inputs_keeps_the_host_open(ctest_t *test) {
    uint64_t steps;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    leave_free(test, PAIR_STEP_MARK - 1);
    steps = simfs_steps(&kit_fs);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_LOW_SPACE);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), steps);
    CHECK(test, evhost_is_open(&kit_host));
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 1);
    CHECK_EQ_I64(test, kit_ask(2, ACT_REPLY), EVHOST_FULL);
    CHECK_EQ_U64(test, kit_outlet.count, 0);
    leave_free(test, PAIR_STEP_MARK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kit_outlet.count, 1);
}

static void t_space_low_below_the_step_mark_with_routed_records(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    leave_free(test, PAIR_STEP_MARK - 8);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[BACK]), 0);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_LOW_SPACE);
    CHECK(test, evhost_is_open(&kit_host));
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, BACK), 1);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_NONE, 0}));
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_back_state()->orders, 1);
}

static void t_space_idle_is_not_low_space(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    leave_free(test, 8);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
}

static void t_space_between_the_marks_queued_inputs_drain_and_pushes_are_full(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    for (uint64_t value = 1; value <= 4; value++) CHECK_EQ_I64(test, kit_ask(value, ACT_ORDER), EVHOST_OK);
    leave_free(test, PAIR_STEP_MARK + 8192);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_I64(test, kit_ask(9, ACT_QUIET), EVHOST_FULL);
    CHECK_EQ_U64(test, pair_front_state()->dones, 4);
    CHECK(test, kit_states_match());
}

static void t_space_the_open_sequence_is_exempt_from_the_marks(ctest_t *test) {
    uint64_t size;
    kit_reset();
    pair_knob.started_reply = true;
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    leave_free(test, PAIR_FLOOR);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_LOW_SPACE);
    evhost_close(&kit_host);
    size = kit_file_size();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK(test, kit_file_size() > size);
    CHECK(test, kit_file_size() - size <= PAIR_FLOOR);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_FULL);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
}

CTEST_SUITE("evhost_space",
            {"space_marks_reproduce_the_demo_figures", t_space_marks_reproduce_the_demo_figures},
            {"space_marks_follow_the_formula_for_the_pair", t_space_marks_follow_the_formula_for_the_pair},
            {"space_low_below_the_step_mark_with_inputs_keeps_the_host_open",
             t_space_low_below_the_step_mark_with_inputs_keeps_the_host_open},
            {"space_low_below_the_step_mark_with_routed_records",
             t_space_low_below_the_step_mark_with_routed_records},
            {"space_idle_is_not_low_space", t_space_idle_is_not_low_space},
            {"space_between_the_marks_queued_inputs_drain_and_pushes_are_full",
             t_space_between_the_marks_queued_inputs_drain_and_pushes_are_full},
            {"space_the_open_sequence_is_exempt_from_the_marks", t_space_the_open_sequence_is_exempt_from_the_marks})
