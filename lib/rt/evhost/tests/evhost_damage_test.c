#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

static evhost_config config;
static evhost_report report;

static bool area_zero(void) {
    for (uint32_t index = 0; index < kit_host.area_cap; index++) {
        if (kit_host.area[index] != 0) return false;
    }
    return true;
}

static void open_checked(ctest_t *test, bool check_states) {
    kit_reset();
    config = kit_config(&pair_application);
    config.check_states = check_states;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
}

static evhost_rc stray_group(ctest_t *test, uint16_t cheat) {
    pair_knob.stray_cheat = cheat;
    CHECK_EQ_I64(test, kit_ask(41, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(42, ACT_STRAY), EVHOST_OK);
    return evhost_run(&kit_host, NULL);
}

static void expect_damaged(ctest_t *test, evhost_rc result, uint64_t size) {
    CHECK_EQ_I64(test, result, EVHOST_DAMAGED);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
    CHECK_EQ_U64(test, kit_file_size(), size);
    CHECK_EQ_U64(test, kit_outlet.count, 0);
    CHECK(test, area_zero());
    pair_knob.stray_cheat = CHEAT_NONE;
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.torn_bytes, 0);
    CHECK_EQ_U64(test, pair_front_state()->asks, 0);
    CHECK(test, kit_states_match());
}

static void t_damage_area_is_zero_at_open_and_after_every_commit(ctest_t *test) {
    open_checked(test, true);
    CHECK(test, area_zero());
    CHECK_EQ_I64(test, kit_ask(1, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_job(2), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK(test, area_zero());
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK(test, area_zero());
}

static void t_damage_changed_earlier_step_with_the_check_is_damaged(ctest_t *test) {
    uint64_t size;
    open_checked(test, true);
    size = kit_file_size();
    expect_damaged(test, stray_group(test, CHEAT_WRITE), size);
}

static void t_damage_resealed_earlier_step_with_the_check_is_damaged(ctest_t *test) {
    uint64_t size;
    open_checked(test, true);
    size = kit_file_size();
    expect_damaged(test, stray_group(test, CHEAT_RESEAL), size);
}

static void t_damage_changed_earlier_step_without_the_check_is_damaged(ctest_t *test) {
    uint64_t size;
    open_checked(test, false);
    size = kit_file_size();
    expect_damaged(test, stray_group(test, CHEAT_WRITE), size);
}

static void t_damage_resealed_earlier_step_without_the_check_is_committed(ctest_t *test) {
    uint32_t count;
    uint64_t sum = 0;
    open_checked(test, false);
    CHECK_EQ_I64(test, stray_group(test, CHEAT_RESEAL), EVHOST_OK);
    count = kit_walk();
    for (uint32_t index = 0; index < count; index++) {
        if (kit_records[index].kind == DESK_ASK && kit_records[index].system == FRONT) sum += kit_records[index].value;
    }
    CHECK_EQ_U64(test, sum, 40 + 42);
    CHECK_EQ_U64(test, pair_front_state()->ask_sum, 41 + 42);
}

static void t_damage_in_the_start_group_fails_the_open(ctest_t *test) {
    uint64_t size;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    evhost_close(&kit_host);
    size = kit_file_size();
    pair_knob.started_cheat = CHEAT_RESEAL;
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_DAMAGED);
    CHECK(test, !kit_lock_held());
    CHECK(test, kit_file_size() > size);
    pair_knob.started_cheat = CHEAT_NONE;
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK(test, kit_states_match());
}

static void t_damage_to_the_inbox_storage_is_a_defined_stop(ctest_t *test) {
    uint64_t size;
    open_checked(test, true);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    size = kit_file_size();
    kit_host.inboxes[FRONT].bytes[kit_host.inboxes[FRONT].first] = 0;
    kit_host.inboxes[FRONT].bytes[kit_host.inboxes[FRONT].first + 1u] = 0;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_DAMAGED);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK_EQ_U64(test, kit_file_size(), size);
}

static void t_damage_input_whose_step_fails_is_a_defined_stop(ctest_t *test) {
    uint64_t size;
    desk_ask ask;
    evinbox_entry entry = {0, 0, NULL};
    unsigned char *stored;
    open_checked(test, true);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(2, ACT_REPLY), EVHOST_OK);
    size = kit_file_size();
    CHECK(test, evinbox_peek(&kit_host.inboxes[FRONT], &entry));
    stored = (unsigned char *)(uintptr_t)entry.payload;
    memcpy(&ask, stored, sizeof ask);
    ask.act = ACT_HIGH + 1;
    memcpy(stored, &ask, sizeof ask);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_DAMAGED);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK_EQ_U64(test, kit_file_size(), size);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, DESK_ASK), 0);
}

CTEST_SUITE("evhost_damage",
            {"damage_area_is_zero_at_open_and_after_every_commit",
             t_damage_area_is_zero_at_open_and_after_every_commit},
            {"damage_changed_earlier_step_with_the_check_is_damaged",
             t_damage_changed_earlier_step_with_the_check_is_damaged},
            {"damage_resealed_earlier_step_with_the_check_is_damaged",
             t_damage_resealed_earlier_step_with_the_check_is_damaged},
            {"damage_changed_earlier_step_without_the_check_is_damaged",
             t_damage_changed_earlier_step_without_the_check_is_damaged},
            {"damage_resealed_earlier_step_without_the_check_is_committed",
             t_damage_resealed_earlier_step_without_the_check_is_committed},
            {"damage_in_the_start_group_fails_the_open", t_damage_in_the_start_group_fails_the_open},
            {"damage_to_the_inbox_storage_is_a_defined_stop", t_damage_to_the_inbox_storage_is_a_defined_stop},
            {"damage_input_whose_step_fails_is_a_defined_stop",
             t_damage_input_whose_step_fails_is_a_defined_stop})
