#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/reopen_steps.h"

static exit_reopen_findings found;

static void t_crash_during_redelivery_recovers(ctest_t *test) {
    redelivery_death_points(test, 0u, 5u);
}

static uint32_t opening_delivery_of(uint32_t process) {
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        if (exit_outlet.seen[index].process == process && exit_outlet.seen[index].opening) return index;
    }
    return EXIT_NOT_FOUND;
}

static void t_redelivery_death_check_delivery_after_death_is_caught(ctest_t *test) {
    uint32_t middle;
    uint32_t copied;
    (void)exit_redelivery_points(0);
    exit_redelivery_death(1, EXIT_DIE_AFTER_PUSH, &found);
    CHECK_EQ_U64(test, found.middle_wrong, 0);
    middle = exit_outlet.process - 1u;
    CHECK_EQ_U64(test, exit_redelivery_prefix_mismatches(middle, 1), 0);
    copied = opening_delivery_of(exit_outlet.process);
    CHECK(test, copied != EXIT_NOT_FOUND && exit_outlet.count < EXIT_DELIVERIES);
    exit_outlet.seen[exit_outlet.count] = exit_outlet.seen[copied];
    exit_outlet.seen[exit_outlet.count].process = middle;
    exit_outlet.count++;
    CHECK(test, exit_redelivery_prefix_mismatches(middle, 1) > 0);
}

CTEST_SUITE("redelivery_death_1", {"crash_during_redelivery_recovers", t_crash_during_redelivery_recovers},
            {"redelivery_death_check_delivery_after_death_is_caught",
             t_redelivery_death_check_delivery_after_death_is_caught})
