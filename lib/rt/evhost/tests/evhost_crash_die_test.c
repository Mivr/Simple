#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/crash.h"

static crash_findings findings;
static evhost_config config;

static void expect_sound(ctest_t *test) {
    CHECK(test, findings.reopened);
    CHECK(test, findings.states_match);
    CHECK(test, findings.records > 0);
    CHECK_EQ_U64(test, findings.unsynced, 0);
    CHECK_EQ_U64(test, findings.missing, 0);
    CHECK_EQ_U64(test, findings.undelivered, 0);
    CHECK_EQ_U64(test, findings.doubled, 0);
    CHECK_EQ_U64(test, findings.effects_doubled, 0);
    CHECK_EQ_U64(test, findings.links_wrong, 0);
    CHECK_EQ_U64(test, findings.unknown_early, 0);
    CHECK_EQ_U64(test, findings.unknown_twice, 0);
}

static void t_crash_die_at_every_file_step_then_reopen(ctest_t *test) {
    uint64_t steps = crash_scenario_steps();
    uint64_t unknowns = 0;
    uint64_t effects_twice = 0;
    uint64_t effects_doubled = 0;
    CHECK(test, steps > 20);
    for (uint64_t step = 1; step <= steps; step++) {
        kit_reset();
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
        crash_first_process();
        CHECK(test, simfs_revive(&kit_fs));
        kit_process_died();
        crash_second_process(&findings);
        expect_sound(test);
        unknowns += kit_outlet.unknowns;
        effects_doubled += findings.effects_doubled;
        effects_twice += kit_outlet.effects > 3u;
    }
    CHECK(test, unknowns > 0);
    CHECK_EQ_U64(test, effects_doubled, 0);
    CHECK_EQ_U64(test, effects_twice, 0);
}

static void t_crash_without_a_fault_is_sound(ctest_t *test) {
    kit_reset();
    crash_first_process();
    CHECK_EQ_U64(test, kit_outlet.unknowns, 1);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_OK);
    kit_process_died();
    crash_second_process(&findings);
    expect_sound(test);
    CHECK_EQ_U64(test, kit_outlet.effects, 3);
}

static uint32_t unknown_asks(void) {
    uint32_t count = kit_walk();
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (record->system == FRONT && record->kind == DESK_ASK && record->value >= KIT_UNKNOWN_BASE) found++;
    }
    return found;
}

static void t_crash_after_the_start_group_loses_a_pushed_unknown_outcome(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_EFFECT), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    evhost_close(&kit_host);
    kit_outlet.push_unknown = true;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kit_outlet.unknowns, 1);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_OK);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, 1}));
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IO);
    CHECK(test, simfs_revive(&kit_fs));
    kit_process_died();
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, kit_outlet.unknowns, 1);
    CHECK_EQ_U64(test, unknown_asks(), 0);
}

CTEST_SUITE("evhost_crash_die", {"crash_die_at_every_file_step_then_reopen", t_crash_die_at_every_file_step_then_reopen},
            {"crash_without_a_fault_is_sound", t_crash_without_a_fault_is_sound},
            {"crash_after_the_start_group_loses_a_pushed_unknown_outcome",
             t_crash_after_the_start_group_loses_a_pushed_unknown_outcome})
