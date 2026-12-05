#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum { STEPS_FEWEST = 20, JOBS_PUSHED = 3 };

static evhost_config config;
static const evhost_wait_kind ask_waits[] = {{.system = FRONT, .kind = DESK_ASK}};
static const evhost_wait_kind job_waits[] = {{.system = BACK, .kind = WORK_JOB}};

static evhost_rc open_pair(const evhost_wait_kind *waits, uint16_t group_steps) {
    config = kit_config(&pair_application);
    config.group_steps = group_steps;
    config.wait_kinds = waits;
    config.wait_kind_count = waits == NULL ? 0 : 1;
    config.reserve_bytes = evhost_drain_bytes(&config);
    return kit_open(&config, NULL);
}

static uint32_t replies_delivered(void) {
    uint32_t replies = 0;
    for (uint32_t index = 0; index < kit_outlet.count && index < KIT_SEEN; index++) {
        const kit_seen *seen = &kit_outlet.seen[index];
        if (seen->system == FRONT && seen->kind == DESK_REPLY && !seen->again) replies++;
    }
    return replies;
}

static uint32_t reply_after_a_waiting_ask(const evhost_wait_kind *waits) {
    kit_reset();
    if (open_pair(waits, 1) != EVHOST_OK || kit_job(5) != EVHOST_OK) return UINT32_MAX;
    if (evhost_run(&kit_host, NULL) != EVHOST_OK || kit_ask(9, ACT_QUIET) != EVHOST_OK) return UINT32_MAX;
    if (evhost_run(&kit_host, NULL) != EVHOST_OK) return UINT32_MAX;
    return replies_delivered();
}

static void t_a_close_never_delays_a_reply(ctest_t *test) {
    CHECK_EQ_U64(test, reply_after_a_waiting_ask(ask_waits), 1);
    CHECK_EQ_U64(test, pair_front_state()->asks, 0);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
    simclock_advance(&kit_clock, EVHOST_WAIT_MS);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, pair_front_state()->asks, 1);
    CHECK(test, kit_states_match());
    CHECK_EQ_U64(test, reply_after_a_waiting_ask(NULL), 0);
    CHECK_EQ_U64(test, pair_front_state()->asks, 1);
}

static void t_a_close_shares_the_group_of_a_reply(ctest_t *test) {
    uint64_t fsyncs;
    kit_reset();
    CHECK_EQ_I64(test, open_pair(ask_waits, KIT_GROUP_STEPS), EVHOST_OK);
    CHECK_EQ_I64(test, kit_job(5), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(9, ACT_QUIET), EVHOST_OK);
    fsyncs = simfs_fsyncs(&kit_fs);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 2);
    CHECK_EQ_U64(test, replies_delivered(), 1);
    CHECK_EQ_U64(test, pair_front_state()->asks, 1);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
}

static void first_process(void) {
    (void)open_pair(job_waits, KIT_GROUP_STEPS);
    (void)kit_ask(1, ACT_REPLY);
    (void)evhost_run(&kit_host, NULL);
    (void)kit_job(2);
    (void)evhost_run(&kit_host, NULL);
    (void)kit_ask(3, ACT_REPLY);
    (void)evhost_run(&kit_host, NULL);
    (void)kit_job(4);
    (void)evhost_run(&kit_host, NULL);
    simclock_advance(&kit_clock, EVHOST_WAIT_MS);
    (void)evhost_run(&kit_host, NULL);
    (void)kit_job(6);
    evhost_close(&kit_host);
}

static bool replies_were_durable(uint32_t count) {
    for (uint32_t index = 0; index < kit_outlet.count && index < KIT_SEEN; index++) {
        const kit_seen *seen = &kit_outlet.seen[index];
        if (seen->again) continue;
        if (!kit_in_file(count, seen->system, seen->seq) || seen->synced_end != seen->file_end) return false;
    }
    return true;
}

static void second_process(ctest_t *test) {
    uint32_t count;
    pair_reset();
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    count = kit_walk();
    CHECK(test, count != UINT32_MAX);
    CHECK(test, replies_were_durable(count));
    CHECK(test, kit_states_match());
    CHECK(test, pair_back_state()->jobs <= JOBS_PUSHED);
    CHECK(test, !kit_host.waits[BACK].held);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK(test, kit_states_match());
    evhost_close(&kit_host);
}

static uint64_t scenario_steps(ctest_t *test) {
    kit_reset();
    first_process();
    CHECK_EQ_U64(test, pair_back_state()->jobs, JOBS_PUSHED);
    CHECK_EQ_U64(test, pair_front_state()->asks, 2);
    return simfs_steps(&kit_fs);
}

static void t_a_crash_between_the_reply_and_the_close_reopens_whole(ctest_t *test) {
    uint64_t steps = scenario_steps(test);
    CHECK(test, steps > STEPS_FEWEST);
    for (uint64_t step = 1; step <= steps; step++) {
        kit_reset();
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
        first_process();
        CHECK(test, simfs_revive(&kit_fs));
        kit_process_died();
        second_process(test);
    }
}

static void t_a_crash_point_between_the_reply_and_the_close_reopens_whole(ctest_t *test) {
    uint64_t steps = scenario_steps(test);
    for (uint64_t step = 1; step <= steps; step++) {
        kit_reset();
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_CRASH, step}));
        first_process();
        kit_process_died();
        second_process(test);
    }
}

static void t_a_crash_before_the_close_is_written_loses_only_the_close(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, open_pair(job_waits, KIT_GROUP_STEPS), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, replies_delivered(), 1);
    CHECK_EQ_I64(test, kit_job(2), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
    kit_process_died();
    pair_reset();
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, pair_front_state()->asks, 1);
    CHECK_EQ_U64(test, pair_back_state()->jobs, 0);
    CHECK_EQ_U64(test, pair_back_state()->starts, 2);
    CHECK(test, kit_states_match());
}

CTEST_SUITE("evhost_wait_crash", {"a_close_never_delays_a_reply", t_a_close_never_delays_a_reply},
            {"a_close_shares_the_group_of_a_reply", t_a_close_shares_the_group_of_a_reply},
            {"a_crash_between_the_reply_and_the_close_reopens_whole",
             t_a_crash_between_the_reply_and_the_close_reopens_whole},
            {"a_crash_point_between_the_reply_and_the_close_reopens_whole",
             t_a_crash_point_between_the_reply_and_the_close_reopens_whole},
            {"a_crash_before_the_close_is_written_loses_only_the_close",
             t_a_crash_before_the_close_is_written_loses_only_the_close})
