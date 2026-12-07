#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

static bool area_is_zero(void) {
    const unsigned char *memory = kit_memory();
    uint32_t index;
    for (index = 0; index < KIT_SLOT_BYTES; index++) {
        if (memory[index] != 0) return false;
    }
    return true;
}

static uint64_t count_inputs(void) {
    rawfile_record record;
    uint32_t index = 0;
    uint64_t inputs = 0;
    while (kit_record_at(UINT64_MAX, index, &record, NULL)) {
        if (record.type == RAWFILE_RECEIVED) inputs++;
        if (record.type == RAWFILE_EVENT && record.head.cause == 0) inputs++;
        index++;
    }
    return inputs;
}

static void t_same_on_a_clean_file(ctest_t *test) {
    evreplay_config config;
    evreplay_report report;
    static kit_model model;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK_EQ_I64(test, report.result, EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.steps, count_inputs());
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK_EQ_U64(test, report.imported, 0);
    CHECK_EQ_U64(test, report.torn_bytes, 0);
    CHECK(test, report.records > report.steps);
    CHECK_EQ_U64(test, report.offset, 0);
    CHECK_EQ_U64(test, report.byte, 0);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, evreplay_kit_states_match(&model));
    CHECK_EQ_U64(test, evreplay_next_seq(kit_replayed(), FRONT), host_next_seq(FRONT));
    CHECK_EQ_U64(test, evreplay_next_seq(kit_replayed(), TALLY), host_next_seq(TALLY));
}

static void t_final_states_equal_an_independent_fold(ctest_t *test) {
    evreplay_config config;
    static kit_model model;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    CHECK_EQ_I64(test, replay_kit_replay(&config, NULL), EVREPLAY_SAME);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, model.book.refused >= 2);
    CHECK(test, model.book.marks >= 2);
    CHECK(test, model.totals.refused >= 1);
    CHECK(test, model.book.replies > 0);
    CHECK(test, evreplay_kit_states_match(&model));
}

static void t_group_area_zeroed_before_the_first_step_and_after_each_group(ctest_t *test) {
    evreplay_config config;
    evreplay_report report;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    memset(kit_memory(), 0xA5, KIT_MEMORY_BYTES);
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK(test, report.steps > 4);
    CHECK(test, area_is_zero());
    memset(kit_memory(), 0x5A, KIT_SLOT_BYTES);
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK(test, area_is_zero());
}

static void t_memory_bytes_counts_two_slots_and_windows(ctest_t *test) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    CHECK_EQ_U64(test, evreplay_memory_bytes(&config), KIT_MEMORY_BYTES);
    CHECK_EQ_U64(test, evreplay_memory_bytes(NULL), 0);
    config.group_bytes = RAWFILE_MIN_GROUP_BYTES - 1u;
    CHECK_EQ_U64(test, evreplay_memory_bytes(&config), 0);
    config = evreplay_kit_config(&replay_app);
    config.group_bytes = RAWFILE_MAX_GROUP_BYTES + 1u;
    CHECK_EQ_U64(test, evreplay_memory_bytes(&config), 0);
    config = evreplay_kit_config(&replay_app);
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES - 8u;
    CHECK_EQ_U64(test, evreplay_memory_bytes(&config), 0);
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES + 4u;
    CHECK_EQ_U64(test, evreplay_memory_bytes(&config), 0);
    config = evreplay_kit_config(NULL);
    CHECK_EQ_U64(test, evreplay_memory_bytes(&config), 0);
    config = evreplay_kit_config(&replay_app);
    config.group_bytes = RAWFILE_MIN_GROUP_BYTES + 1u;
    CHECK_EQ_U64(test, evreplay_memory_bytes(&config), 2u * (RAWFILE_MIN_GROUP_BYTES + 48u) + 3u * KIT_WINDOW_BYTES);
}

static void t_accessors_answer_only_after_same(ctest_t *test) {
    evreplay_config config;
    uint32_t bytes = 7;
    CHECK_EQ_U64(test, evreplay_next_seq(NULL, FRONT), 0);
    CHECK_EQ_U64(test, evreplay_selector(NULL, FRONT, "desk.book"), EVPLAN_NONE);
    CHECK(test, evreplay_state(NULL, FRONT, 0, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    CHECK_EQ_I64(test, replay_kit_replay(&config, NULL), EVREPLAY_SAME);
    CHECK(test, evreplay_selector(kit_replayed(), FRONT, "desk.book") != EVPLAN_NONE);
    CHECK_EQ_U64(test, evreplay_selector(kit_replayed(), FRONT, "desk.none"), EVPLAN_NONE);
    CHECK_EQ_U64(test, evreplay_next_seq(kit_replayed(), 2), 0);
    CHECK(test, kit_seal_change(RAWFILE_HEADER_BYTES + 24, 0x01));
    CHECK(test, replay_kit_replay(&config, NULL) != EVREPLAY_SAME);
    CHECK_EQ_U64(test, evreplay_next_seq(kit_replayed(), FRONT), 0);
    CHECK_EQ_U64(test, evreplay_selector(kit_replayed(), FRONT, "desk.book"), EVPLAN_NONE);
    CHECK(test, evreplay_state(kit_replayed(), FRONT, 0, &bytes) == NULL);
}

CTEST_SUITE("evreplay_run", {"same_on_a_clean_file", t_same_on_a_clean_file},
            {"final_states_equal_an_independent_fold", t_final_states_equal_an_independent_fold},
            {"group_area_zeroed_before_the_first_step_and_after_each_group",
             t_group_area_zeroed_before_the_first_step_and_after_each_group},
            {"memory_bytes_counts_two_slots_and_windows", t_memory_bytes_counts_two_slots_and_windows},
            {"accessors_answer_only_after_same", t_accessors_answer_only_after_same})
