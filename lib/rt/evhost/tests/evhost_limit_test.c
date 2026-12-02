#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum { PAIR_STEP_MARK = 171336 };

static evhost_config config;
static evhost_report report;
static uint64_t effect_seq;

static uint32_t unknown_asks(void) {
    uint32_t count = kit_walk();
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (record->system == FRONT && record->kind == DESK_ASK && record->value >= KIT_UNKNOWN_BASE) found++;
    }
    return found;
}

static bool effect_delivered_from(uint32_t first) {
    for (uint32_t index = first; index < kit_outlet.count && index < KIT_SEEN; index++) {
        const kit_seen *seen = &kit_outlet.seen[index];
        if (seen->system == FRONT && seen->kind == DESK_EFFECT && seen->seq == effect_seq) return true;
    }
    return false;
}

static void open_effect_and_close(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_EFFECT), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kit_outlet.effects, 1);
    effect_seq = kit_outlet.seen[0].seq;
    evhost_close(&kit_host);
    kit_outlet.push_unknown = true;
}

static void expect_answered_in_memory(ctest_t *test) {
    CHECK_EQ_U64(test, kit_outlet.unknowns, 1);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_OK);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, EV_KIND_STARTED), 2);
}

static void expect_answer_lost(ctest_t *test, uint64_t redelivered) {
    uint32_t first = kit_outlet.count;
    pair_knob.started_reply = false;
    pair_knob.started_refuse = false;
    kit_outlet.refuse_at = 0;
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, redelivered);
    CHECK(test, !effect_delivered_from(first));
    CHECK_EQ_U64(test, kit_outlet.unknowns, 1);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 0);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, unknown_asks(), 0);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, DESK_EFFECT), 1);
    CHECK(test, kit_states_match());
}

static void expect_last_redelivered(ctest_t *test, uint16_t kind) {
    const kit_seen *last = &kit_outlet.seen[(kit_outlet.count - 1u) % KIT_SEEN];
    CHECK_EQ_U64(test, last->kind, kind);
    CHECK(test, last->again);
}

static void t_a_pushed_answer_is_lost_when_a_start_group_outlet_is_refused(ctest_t *test) {
    open_effect_and_close(test);
    pair_knob.started_reply = true;
    kit_outlet.refuse_at = kit_outlet.count + 2u;
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OUTLET);
    CHECK(test, !evhost_is_open(&kit_host));
    expect_answered_in_memory(test);
    CHECK(test, kit_outlet.seen[kit_outlet.count - 1u].kind == DESK_REPLY && !kit_outlet.seen[kit_outlet.count - 1u].again);
    expect_answer_lost(test, 1);
    expect_last_redelivered(test, DESK_REPLY);
}

static void t_a_pushed_answer_is_lost_when_start_group_refusals_hit_the_limit(ctest_t *test) {
    open_effect_and_close(test);
    pair_knob.started_refuse = true;
    config.refusal_limit = 1;
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_REFUSALS);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK_EQ_U64(test, kit_outlet.unknowns, 1);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_OK);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, EV_KIND_STEP_REFUSED), 1);
    expect_answer_lost(test, 1);
    expect_last_redelivered(test, EV_KIND_STEP_REFUSED);
}

static void t_a_pushed_answer_is_lost_when_closed_before_the_first_run_commits(ctest_t *test) {
    open_effect_and_close(test);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    expect_answered_in_memory(test);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 1);
    evhost_close(&kit_host);
    expect_answer_lost(test, 0);
}

static void leave_free(ctest_t *test, uint64_t free_bytes) {
    simfs_fault_t limit = {.kind = SIMFS_FAULT_NO_SPACE, .arg = kit_file_size() + free_bytes};
    CHECK(test, simfs_fault(&kit_fs, &limit));
}

static void t_a_pushed_answer_is_lost_when_a_low_space_restart_finds_push_full(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_EFFECT), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    effect_seq = kit_outlet.seen[0].seq;
    CHECK_EQ_I64(test, kit_ask(2, ACT_QUIET), EVHOST_OK);
    leave_free(test, PAIR_STEP_MARK - 1u);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_LOW_SPACE);
    evhost_close(&kit_host);
    kit_outlet.push_unknown = true;
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, kit_outlet.unknowns, 1);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_FULL);
    CHECK(test, kit_host.free_bytes < kit_host.step_mark && kit_host.step_mark < kit_host.push_mark);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 0);
    evhost_close(&kit_host);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_NONE, 0}));
    expect_answer_lost(test, 0);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, DESK_ASK), 1);
}

CTEST_SUITE("evhost_limit",
            {"a_pushed_answer_is_lost_when_a_start_group_outlet_is_refused",
             t_a_pushed_answer_is_lost_when_a_start_group_outlet_is_refused},
            {"a_pushed_answer_is_lost_when_start_group_refusals_hit_the_limit",
             t_a_pushed_answer_is_lost_when_start_group_refusals_hit_the_limit},
            {"a_pushed_answer_is_lost_when_closed_before_the_first_run_commits",
             t_a_pushed_answer_is_lost_when_closed_before_the_first_run_commits},
            {"a_pushed_answer_is_lost_when_a_low_space_restart_finds_push_full",
             t_a_pushed_answer_is_lost_when_a_low_space_restart_finds_push_full})
