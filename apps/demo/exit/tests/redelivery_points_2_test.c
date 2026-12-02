#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/crash_steps.h"

static void t_redelivered_effect_is_not_performed(ctest_t *test) {
    redelivery_points(test, 1u, 2u);
}

static void t_redelivery_check_effect_performed_twice_is_caught(ctest_t *test) {
    exit_delivery_check deliveries;
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    CHECK(test, exit_outlet.effect_count > 0 && exit_outlet.effect_count < EXIT_DELIVERIES);
    exit_outlet.effects[exit_outlet.effect_count] = exit_outlet.effects[0];
    exit_outlet.effect_count++;
    exit_check_deliveries(count, &deliveries);
    CHECK_EQ_U64(test, deliveries.effects_twice, 1);
    CHECK(test, !exit_deliveries_sound(&deliveries));
}

CTEST_SUITE("redelivery_points_2", {"redelivered_effect_is_not_performed", t_redelivered_effect_is_not_performed},
            {"redelivery_check_effect_performed_twice_is_caught", t_redelivery_check_effect_performed_twice_is_caught})
