#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/damage_steps.h"

enum { OUTPUT_CASES = 6 * 3, INPUT_CASES = 17, HEAD_CASES = 6 * 7, REPLAY_SHIFT = 8 };

static exit_damage_findings found;
static exit_states hosted;
static exit_states folded;

static void inputs_and_reserved(exit_case_list *list) {
    exit_cases_resealed_inputs(list);
    exit_case_reserved_payload(list);
}

static void t_resealed_output_replays_different_at_its_offset(ctest_t *test) {
    damage_expect_cases(test, exit_cases_resealed_outputs, OUTPUT_CASES);
}

static void t_resealed_input_answers_as_sections_8_and_10_state(ctest_t *test) {
    damage_expect_cases(test, inputs_and_reserved, INPUT_CASES);
}

static void t_resealed_head_answers_as_sections_8_and_10_state(ctest_t *test) {
    damage_expect_cases(test, exit_cases_resealed_heads, HEAD_CASES);
}

static void t_resealed_input_replays_same_as_replay_does_not_prove_inputs(ctest_t *test) {
    damage_expect_cases(test, exit_case_duplicate_amount, 1);
}

static void t_damage_check_wrong_replay_offset_is_caught(ctest_t *test) {
    const exit_damage_case *chosen = damage_first_case(exit_cases_resealed_outputs);
    CHECK(test, chosen != NULL);
    exit_damage_run(&chosen->damage, &found);
    CHECK_EQ_U64(test, exit_damage_judge(&chosen->expect, &found), 0);
    found.replay_offset += REPLAY_SHIFT;
    CHECK_EQ_U64(test, exit_damage_judge(&chosen->expect, &found), 2);
}

static uint32_t first_tally_added(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (exit_records[index].system == DEMO_TALLY && exit_records[index].kind == COUNTS_ADDED) return index;
    }
    return EXIT_NOT_FOUND;
}

static void t_damage_check_state_not_folded_is_caught(ctest_t *test) {
    const exit_damage_case *chosen = damage_first_case(exit_case_duplicate_amount);
    uint32_t count;
    uint32_t dropped;
    CHECK(test, chosen != NULL);
    exit_damage_run(&chosen->damage, &found);
    CHECK_EQ_U64(test, exit_damage_judge(&chosen->expect, &found), 0);
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    CHECK(test, exit_host_states(&exit_host, &hosted));
    count = exit_walk();
    dropped = first_tally_added(count);
    CHECK(test, dropped != EXIT_NOT_FOUND);
    exit_records[dropped].type = RAWFILE_OPEN;
    exit_fold(count, &folded);
    found.states_differ = exit_states_differ(&hosted, &folded);
    CHECK_EQ_U64(test, found.states_differ, 8);
    CHECK(test, exit_damage_judge(&chosen->expect, &found) != 0);
    evhost_close(&exit_host);
}

CTEST_SUITE("resealed_records",
            {"resealed_output_replays_different_at_its_offset", t_resealed_output_replays_different_at_its_offset},
            {"resealed_input_answers_as_sections_8_and_10_state", t_resealed_input_answers_as_sections_8_and_10_state},
            {"resealed_head_answers_as_sections_8_and_10_state", t_resealed_head_answers_as_sections_8_and_10_state},
            {"resealed_input_replays_same_as_replay_does_not_prove_inputs",
             t_resealed_input_replays_same_as_replay_does_not_prove_inputs},
            {"damage_check_wrong_replay_offset_is_caught", t_damage_check_wrong_replay_offset_is_caught},
            {"damage_check_state_not_folded_is_caught", t_damage_check_state_not_folded_is_caught})
