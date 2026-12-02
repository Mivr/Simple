#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

static evhost_config config;

static void open_checked(ctest_t *test, uint16_t limit) {
    kit_reset();
    config = kit_config(&pair_application);
    config.refusal_limit = limit;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    kit_outlet.check_states = true;
}

static void t_refusal_stores_the_input_and_one_refusal_delivered_as_an_outlet(ctest_t *test) {
    evhost_ran ran;
    uint32_t count;
    open_checked(test, 4);
    CHECK_EQ_I64(test, kit_ask(8, ACT_REFUSE), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.refused, 1);
    CHECK_EQ_U64(test, ran.outlets, 1);
    CHECK_EQ_U64(test, kit_outlet.count, 1);
    CHECK_EQ_U64(test, kit_outlet.seen[0].kind, EV_KIND_STEP_REFUSED);
    CHECK_EQ_U64(test, kit_outlet.seen[0].system, FRONT);
    CHECK(test, !kit_outlet.seen[0].again);
    count = kit_walk();
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, DESK_ASK), 1);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_STEP_REFUSED), 1);
    CHECK_EQ_U64(test, kit_host.refusals, 1);
    CHECK_EQ_U64(test, pair_front_state()->refusals, 1);
    CHECK(test, kit_states_match());
}

static void t_refusal_refolds_the_system_before_anything_is_delivered(ctest_t *test) {
    open_checked(test, 4);
    CHECK_EQ_I64(test, kit_ask(8, ACT_REFUSE), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kit_outlet.count, 1);
    CHECK(test, kit_outlet.seen[0].states_folded);
    CHECK_EQ_U64(test, pair_front_state()->asks, 1);
    CHECK_EQ_U64(test, pair_front_state()->ask_sum, 8);
}

static void t_refusal_of_a_routed_input_comes_back_to_its_origin(ctest_t *test) {
    uint32_t count;
    uint32_t refused_back = UINT32_MAX;
    uint32_t refused_front = UINT32_MAX;
    open_checked(test, 4);
    CHECK_EQ_I64(test, kit_ask(REFUSED_VALUE, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    for (uint32_t index = 0; index < kit_outlet.count; index++) {
        if (kit_outlet.seen[index].kind != EV_KIND_STEP_REFUSED) continue;
        if (kit_outlet.seen[index].system == BACK) refused_back = index;
        if (kit_outlet.seen[index].system == FRONT) refused_front = index;
        CHECK(test, kit_outlet.seen[index].states_folded);
    }
    CHECK(test, refused_back < refused_front && refused_front != UINT32_MAX);
    count = kit_walk();
    CHECK_EQ_U64(test, kit_count_kind(count, BACK, EV_KIND_STEP_REFUSED), 1);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_STEP_REFUSED), 1);
    CHECK_EQ_U64(test, pair_back_state()->refusals, 1);
    CHECK_EQ_U64(test, pair_back_state()->orders, 1);
    CHECK_EQ_U64(test, kit_host.refusals, 1);
    CHECK(test, kit_states_match());
}

static void t_refusal_limit_stops_the_host_after_delivering(ctest_t *test) {
    open_checked(test, 2);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REFUSE), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(2, ACT_REFUSE), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(3, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK(test, evhost_is_open(&kit_host));
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_REFUSALS);
    CHECK_EQ_U64(test, kit_outlet.count, 2);
    CHECK_EQ_U64(test, kit_outlet.seen[1].kind, EV_KIND_STEP_REFUSED);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, EV_KIND_STEP_REFUSED), 2);
}

static void t_refusal_count_starts_again_at_every_open(ctest_t *test) {
    open_checked(test, 2);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REFUSE), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, kit_host.refusals, 0);
    CHECK_EQ_I64(test, kit_ask(2, ACT_REFUSE), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK(test, evhost_is_open(&kit_host));
}

CTEST_SUITE("evhost_refusal",
            {"refusal_stores_the_input_and_one_refusal_delivered_as_an_outlet",
             t_refusal_stores_the_input_and_one_refusal_delivered_as_an_outlet},
            {"refusal_refolds_the_system_before_anything_is_delivered",
             t_refusal_refolds_the_system_before_anything_is_delivered},
            {"refusal_of_a_routed_input_comes_back_to_its_origin",
             t_refusal_of_a_routed_input_comes_back_to_its_origin},
            {"refusal_limit_stops_the_host_after_delivering", t_refusal_limit_stops_the_host_after_delivering},
            {"refusal_count_starts_again_at_every_open", t_refusal_count_starts_again_at_every_open})
