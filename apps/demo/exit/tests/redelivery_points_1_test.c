#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/crash_steps.h"

static void t_redelivered_effect_is_not_performed(ctest_t *test) {
    redelivery_points(test, 0u, 2u);
}

static void t_redelivery_check_first_delivery_marked_again_is_caught(ctest_t *test) {
    exit_delivery_check deliveries;
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    exit_check_deliveries(count, &deliveries);
    CHECK(test, exit_deliveries_sound(&deliveries));
    CHECK(test, exit_outlet.count > 0);
    exit_outlet.seen[0].again = true;
    exit_check_deliveries(count, &deliveries);
    CHECK_EQ_U64(test, deliveries.again_wrong, 1);
    CHECK(test, !exit_deliveries_sound(&deliveries));
}

CTEST_SUITE("redelivery_points_1", {"redelivered_effect_is_not_performed", t_redelivered_effect_is_not_performed},
            {"redelivery_check_first_delivery_marked_again_is_caught",
             t_redelivery_check_first_delivery_marked_again_is_caught})
