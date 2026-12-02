#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

static evhost_report report;
static evhost_config config;

static uint32_t index_of_seq(uint32_t count, uint16_t system, uint64_t seq) {
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_OPEN && record->system == system && record->seq == seq) return index;
    }
    return UINT32_MAX;
}

static void run_effect_and_reply(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(21, ACT_EFFECT), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(22, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, kit_outlet.count, 2);
    CHECK_EQ_U64(test, kit_outlet.effects, 1);
    evhost_close(&kit_host);
}

static void t_sequence_reads_free_space_before_the_open_group(ctest_t *test) {
    uint64_t before;
    run_effect_and_reply(test);
    before = kit_file_size();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.free_bytes, 4u * 1024u * 1024u - before);
    CHECK_EQ_U64(test, kit_host.free_bytes, report.free_bytes);
}

static void t_sequence_writes_one_open_group_after_recovery(ctest_t *test) {
    uint64_t before;
    uint32_t count;
    run_effect_and_reply(test);
    before = kit_file_size();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    count = kit_walk();
    for (uint32_t index = 0; index < count; index++) {
        if (kit_records[index].offset == before) CHECK_EQ_I64(test, kit_records[index].type, RAWFILE_OPEN);
    }
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_STARTED), 2);
    CHECK_EQ_U64(test, evhost_starts(&kit_host), 2);
}

static void t_sequence_redelivers_the_last_step_group_with_again(ctest_t *test) {
    kit_seen first[2];
    run_effect_and_reply(test);
    memcpy(first, kit_outlet.seen, sizeof first);
    kit_clear_outlet();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, 2);
    CHECK_EQ_U64(test, kit_outlet.count, 2);
    for (uint32_t index = 0; index < 2; index++) {
        CHECK(test, kit_outlet.seen[index].again);
        CHECK(test, !first[index].again);
        CHECK_EQ_U64(test, kit_outlet.seen[index].seq, first[index].seq);
        CHECK_EQ_I64(test, kit_outlet.seen[index].time_us, first[index].time_us);
        CHECK_EQ_U64(test, kit_outlet.seen[index].kind, first[index].kind);
    }
    CHECK_EQ_U64(test, kit_outlet.effects, 0);
    CHECK_EQ_U64(test, kit_outlet.unknowns, 1);
}

static void t_sequence_accessors_answer_during_redelivery(ctest_t *test) {
    kit_model model;
    run_effect_and_reply(test);
    kit_fold_model(kit_walk(), &model);
    kit_clear_outlet();
    kit_outlet.check_states = true;
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK(test, kit_outlet.seen[0].open);
    CHECK_EQ_U64(test, kit_outlet.seen[0].starts, 2);
    CHECK(test, kit_outlet.seen[0].synced_end > 0);
    CHECK(test, kit_outlet.seen[0].synced_end < kit_file_size());
    CHECK_EQ_U64(test, kit_outlet.count, 2);
    for (uint32_t index = 0; index < 2; index++) {
        CHECK(test, kit_outlet.seen[index].again);
        CHECK(test, kit_outlet.seen[index].states_folded);
        CHECK_EQ_U64(test, kit_outlet.seen[index].next_seq, model.next_seq[FRONT]);
        CHECK_EQ_U64(test, kit_outlet.seen[index].selector, evhost_selector(&kit_host, FRONT, "desk.tally"));
    }
    CHECK(test, kit_outlet.seen[0].selector != EVHOST_NONE);
    CHECK(test, model.next_seq[FRONT] < evhost_next_seq(&kit_host, FRONT));
}

static void t_sequence_push_inside_redelivery_runs_after_started(ctest_t *test) {
    uint32_t count;
    uint32_t started;
    uint32_t pushed;
    run_effect_and_reply(test);
    kit_clear_outlet();
    kit_outlet.push_unknown = true;
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_OK);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 1);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    count = kit_walk();
    started = index_of_seq(count, FRONT, evhost_next_seq(&kit_host, FRONT) - 2u);
    pushed = index_of_seq(count, FRONT, evhost_next_seq(&kit_host, FRONT) - 1u);
    CHECK(test, started < count && pushed < count);
    if (started >= count || pushed >= count) return;
    CHECK_EQ_U64(test, kit_records[started].kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, kit_records[pushed].kind, DESK_ASK);
    CHECK_EQ_U64(test, kit_records[pushed].value, KIT_UNKNOWN_BASE + kit_outlet.seen[0].seq);
    CHECK(test, started < pushed);
    CHECK(test, kit_states_match());
}

static void t_sequence_drops_pushed_inputs_when_the_open_then_fails(ctest_t *test) {
    uint64_t size;
    run_effect_and_reply(test);
    kit_clear_outlet();
    kit_outlet.push_unknown = true;
    kit_outlet.refuse_at = 1;
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OUTLET);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_OK);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 0);
    size = kit_file_size();
    kit_clear_outlet();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, 2);
    CHECK(test, kit_file_size() > size);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, DESK_ASK), 2);
}

static void t_sequence_drops_pushed_inputs_when_the_open_fails_after_start(ctest_t *test) {
    uint32_t count;
    run_effect_and_reply(test);
    kit_clear_outlet();
    kit_outlet.push_unknown = true;
    pair_knob.started_reply = true;
    kit_outlet.refuse_at = 3;
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OUTLET);
    CHECK_EQ_I64(test, kit_outlet.pushed, EVHOST_OK);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 0);
    count = kit_walk();
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_STARTED), 2);
    CHECK_EQ_U64(test, kit_count_kind(count, BACK, EV_KIND_STARTED), 2);
    pair_knob.started_reply = false;
    kit_clear_outlet();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, 1);
    CHECK_EQ_U64(test, kit_outlet.unknowns, 0);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, DESK_ASK), 2);
    CHECK(test, kit_states_match());
}

static void t_sequence_start_group_outlets_are_delivered_not_again(ctest_t *test) {
    kit_reset();
    pair_knob.started_reply = true;
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_U64(test, kit_outlet.count, 1);
    CHECK(test, !kit_outlet.seen[0].again);
    CHECK_EQ_U64(test, kit_outlet.seen[0].kind, DESK_REPLY);
    CHECK_EQ_U64(test, kit_outlet.seen[0].value, 1);
    CHECK_EQ_U64(test, kit_outlet.seen[0].synced_end, kit_file_size());
}

static void t_sequence_start_group_is_redelivered_after_a_restart(ctest_t *test) {
    kit_reset();
    pair_knob.started_reply = true;
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    evhost_close(&kit_host);
    kit_clear_outlet();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, 1);
    CHECK_EQ_U64(test, kit_outlet.count, 2);
    CHECK(test, kit_outlet.seen[0].again);
    CHECK_EQ_U64(test, kit_outlet.seen[0].value, 1);
    CHECK(test, !kit_outlet.seen[1].again);
    CHECK_EQ_U64(test, kit_outlet.seen[1].value, 2);
}

static void t_sequence_start_group_refusals_reach_the_limit(ctest_t *test) {
    uint32_t count;
    kit_reset();
    pair_knob.started_refuse = true;
    config = kit_config(&pair_application);
    config.refusal_limit = 1;
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_REFUSALS);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK_EQ_U64(test, kit_outlet.count, 1);
    CHECK_EQ_U64(test, kit_outlet.seen[0].kind, EV_KIND_STEP_REFUSED);
    CHECK(test, kit_outlet.seen[0].open);
    count = kit_walk();
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_STEP_REFUSED), 1);
    CHECK_EQ_U64(test, kit_count_kind(count, BACK, EV_KIND_STARTED), 0);
}

static void t_sequence_deliver_false_in_the_start_group_is_outlet(ctest_t *test) {
    uint32_t count;
    kit_reset();
    pair_knob.started_reply = true;
    kit_outlet.refuse_at = 1;
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OUTLET);
    CHECK(test, !evhost_is_open(&kit_host));
    count = kit_walk();
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, DESK_REPLY), 1);
    CHECK_EQ_U64(test, kit_count_kind(count, BACK, EV_KIND_STARTED), 1);
}

static void t_sequence_new_file_redelivers_nothing(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, 0);
    CHECK_EQ_U64(test, kit_outlet.count, 0);
}

static void t_sequence_redelivery_needs_a_prior_and_a_current_outlet(ctest_t *test) {
    run_effect_and_reply(test);
    kit_clear_outlet();
    config = kit_config(&pair_narrow_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, 1);
    CHECK_EQ_U64(test, kit_outlet.seen[0].kind, DESK_REPLY);
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_narrow_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(31, ACT_EFFECT), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(32, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, kit_outlet.count, 1);
    evhost_close(&kit_host);
    kit_clear_outlet();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, 1);
    CHECK_EQ_U64(test, kit_outlet.seen[0].kind, DESK_REPLY);
}

static void t_sequence_next_source_after_open_is_the_inbox(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    for (uint16_t system = 0; system < 2; system++) CHECK(test, kit_host.inboxes[system].inbox_next);
    CHECK_EQ_U64(test, kit_host.last_system, EVHOST_NONE);
    CHECK(test, !kit_host.starting);
}

CTEST_SUITE("evhost_sequence",
            {"sequence_reads_free_space_before_the_open_group", t_sequence_reads_free_space_before_the_open_group},
            {"sequence_writes_one_open_group_after_recovery", t_sequence_writes_one_open_group_after_recovery},
            {"sequence_redelivers_the_last_step_group_with_again",
             t_sequence_redelivers_the_last_step_group_with_again},
            {"sequence_accessors_answer_during_redelivery", t_sequence_accessors_answer_during_redelivery},
            {"sequence_push_inside_redelivery_runs_after_started",
             t_sequence_push_inside_redelivery_runs_after_started},
            {"sequence_drops_pushed_inputs_when_the_open_then_fails",
             t_sequence_drops_pushed_inputs_when_the_open_then_fails},
            {"sequence_drops_pushed_inputs_when_the_open_fails_after_start",
             t_sequence_drops_pushed_inputs_when_the_open_fails_after_start},
            {"sequence_start_group_outlets_are_delivered_not_again",
             t_sequence_start_group_outlets_are_delivered_not_again},
            {"sequence_start_group_is_redelivered_after_a_restart",
             t_sequence_start_group_is_redelivered_after_a_restart},
            {"sequence_start_group_refusals_reach_the_limit", t_sequence_start_group_refusals_reach_the_limit},
            {"sequence_deliver_false_in_the_start_group_is_outlet",
             t_sequence_deliver_false_in_the_start_group_is_outlet},
            {"sequence_new_file_redelivers_nothing", t_sequence_new_file_redelivers_nothing},
            {"sequence_redelivery_needs_a_prior_and_a_current_outlet",
             t_sequence_redelivery_needs_a_prior_and_a_current_outlet},
            {"sequence_next_source_after_open_is_the_inbox", t_sequence_next_source_after_open_is_the_inbox})
