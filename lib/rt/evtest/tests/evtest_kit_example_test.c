#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"

static evtest_kit kit;
static _Alignas(8) unsigned char area[4096];
static _Alignas(8) unsigned char scratch[64];
static _Alignas(8) unsigned char journal[8192];

static bool open_kit(void) {
    evtest_config config = {.system_name = "chain", .subsystem = chain_subsystem(CHAIN_ALL, 0),
                            .module = "chain.left", .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = 1024,
                               .inputs = chain_inputs, .input_count = chain_input_count};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void t_a_go_is_answered_by_one_hop_and_folded(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = 2, .reserved = 0};
    chain_hop hop = {.from = 2, .depth = 1};
    evtest_event event = {.kind = CHAIN_GO, .len = sizeof order, .payload = &order, .time_us = 5000};
    evtest_expect expected = {.kind = CHAIN_HOP1, .len = sizeof hop, .payload = &hop};
    CHECK(test, open_kit());
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK(test, evtest_only_output(&kit.bench, &expected));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 1);
}

static void t_a_whole_step_runs_every_handler_and_the_cascade(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = 1, .reserved = 0};
    chain_hop last = {.from = 2, .depth = 3};
    evtest_event event = {.kind = CHAIN_GO, .len = sizeof order, .payload = &order, .time_us = 5000};
    evtest_expect expected = {.kind = CHAIN_HOP3, .len = sizeof last, .payload = &last};
    CHECK(test, open_kit());
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 6);
    CHECK(test, evtest_output_is(&kit.bench, 5, &expected));
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 12);
}

static void t_a_refusal_names_the_module_and_leaves_the_state_refolded(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_WRITE_STATE, .arg = 0, .reserved = 0};
    chain_tally preset = {.folds = 4000000000u, .weight = 7, .refusals = 0, .last_cause = 0};
    evtest_event event = {.kind = CHAIN_GO, .len = sizeof order, .payload = &order, .time_us = 5000};
    CHECK(test, open_kit());
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.tally", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_STR(test, evtest_kit_refusal(&kit).module, "chain.left");
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 7);
    CHECK(test, !evtest_kit_spoiled(&kit));
}

CTEST_SUITE("kit_example",
            {"a_go_is_answered_by_one_hop_and_folded", t_a_go_is_answered_by_one_hop_and_folded},
            {"a_whole_step_runs_every_handler_and_the_cascade", t_a_whole_step_runs_every_handler_and_the_cascade},
            {"a_refusal_names_the_module_and_leaves_the_state_refolded",
             t_a_refusal_names_the_module_and_leaves_the_state_refolded})
