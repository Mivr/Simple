#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

static uint32_t deliveries_not_two_syncs_after(void) {
    uint32_t wrong = 0;
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        if (exit_outlet.seen[index].fsync_delta != 2) wrong++;
    }
    return wrong;
}

static void t_answers_leave_only_after_their_commit_sync(ctest_t *test) {
    exit_delivery_check deliveries;
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    CHECK(test, exit_outlet.count >= EXIT_ASKS);
    CHECK_EQ_U64(test, deliveries_not_two_syncs_after(), 0);
    exit_check_deliveries(count, &deliveries);
    CHECK_EQ_U64(test, deliveries.deliveries, exit_outlet.count);
    CHECK_EQ_U64(test, deliveries.early, 0);
    CHECK_EQ_U64(test, deliveries.unsynced, 0);
    CHECK_EQ_U64(test, deliveries.missing, 0);
    CHECK_EQ_U64(test, deliveries.undelivered, 0);
}

static void t_commit_sync_check_early_delivery_is_caught(ctest_t *test) {
    exit_delivery_check deliveries;
    uint32_t count;
    uint32_t record;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    CHECK(test, exit_outlet.count > 0 && exit_outlet.count < EXIT_DELIVERIES);
    exit_outlet.seen[exit_outlet.count] = exit_outlet.seen[exit_outlet.count - 1u];
    record = exit_find(count, exit_outlet.seen[exit_outlet.count].system, exit_outlet.seen[exit_outlet.count].seq);
    CHECK(test, record != EXIT_NOT_FOUND);
    exit_outlet.seen[exit_outlet.count].fsync_delta = 1;
    exit_outlet.seen[exit_outlet.count].synced_end = exit_records[record].offset;
    exit_outlet.seen[exit_outlet.count].again = true;
    exit_outlet.seen[exit_outlet.count].opening = true;
    exit_outlet.count++;
    exit_check_deliveries(count, &deliveries);
    CHECK_EQ_U64(test, deliveries.early, 1);
    CHECK_EQ_U64(test, deliveries.unsynced, 1);
    CHECK(test, !exit_deliveries_sound(&deliveries));
}

CTEST_SUITE("commit_sync", {"answers_leave_only_after_their_commit_sync", t_answers_leave_only_after_their_commit_sync},
            {"commit_sync_check_early_delivery_is_caught", t_commit_sync_check_early_delivery_is_caught})
