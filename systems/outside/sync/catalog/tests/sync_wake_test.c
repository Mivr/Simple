#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/outside/sync/catalog/sync_before_wake.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/sync/catalog/sync_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {sync_before_wake, sync_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&sync_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {sync_lock, sync_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&sync_catalog, lock, SYNC_CLOCK_WAKE), "");
}

CTEST_SUITE("sync_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
