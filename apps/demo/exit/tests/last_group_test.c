#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

static void t_outlets_of_last_group_are_delivered_again(ctest_t *test) {
    evhost_report report;
    uint32_t expected;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    evhost_close(&exit_host);
    expected = exit_expect_redelivery();
    CHECK(test, expected > 0);
    CHECK_EQ_U64(test, exit_expected_already_delivered(), expected);
    exit_outlet.process++;
    CHECK_EQ_I64(test, exit_open_app(&demo_application, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, expected);
    CHECK_EQ_U64(test, exit_redelivery_mismatches(exit_outlet.process), 0);
    evhost_close(&exit_host);
}

static void t_last_group_check_missing_redelivery_is_caught(ctest_t *test) {
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    evhost_close(&exit_host);
    CHECK(test, exit_expect_redelivery() > 0);
    exit_outlet.process++;
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    CHECK(test, exit_outlet.count > 0);
    exit_outlet.seen[exit_outlet.count - 1u].again = false;
    CHECK(test, exit_redelivery_mismatches(exit_outlet.process) > 0);
    exit_outlet.count--;
    CHECK(test, exit_redelivery_mismatches(exit_outlet.process) > 0);
    evhost_close(&exit_host);
}

CTEST_SUITE("last_group", {"outlets_of_last_group_are_delivered_again", t_outlets_of_last_group_are_delivered_again},
            {"last_group_check_missing_redelivery_is_caught", t_last_group_check_missing_redelivery_is_caught})
