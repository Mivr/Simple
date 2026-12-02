#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/damage_steps.h"

enum { RECORD_CASES = 9 * 14 };

static exit_damage_findings found;

static void t_damaged_record_is_refused_and_the_file_left_alone(ctest_t *test) {
    damage_expect_cases(test, exit_cases_unsealed_records, RECORD_CASES);
}

static void t_damage_check_changed_file_is_caught(ctest_t *test) {
    const exit_damage_case *chosen = damage_first_case(exit_cases_unsealed_records);
    exit_damage undamaged;
    CHECK(test, chosen != NULL);
    exit_damage_run(&chosen->damage, &found);
    CHECK_EQ_U64(test, exit_damage_judge(&chosen->expect, &found), 0);
    undamaged = chosen->damage;
    undamaged.flip = 0;
    exit_damage_run(&undamaged, &found);
    CHECK_EQ_I64(test, found.host, EVHOST_OK);
    exit_damage_run(&chosen->damage, &found);
    CHECK(test, exit_file_write((const unsigned char *)"SIMPLEEV", 8));
    found.file_unchanged = exit_file_equals_damaged();
    CHECK(test, !found.file_unchanged);
    CHECK(test, exit_damage_judge(&chosen->expect, &found) != 0);
}

CTEST_SUITE("damaged_records", {"damaged_record_is_refused_and_the_file_left_alone",
                                t_damaged_record_is_refused_and_the_file_left_alone},
            {"damage_check_changed_file_is_caught", t_damage_check_changed_file_is_caught})
