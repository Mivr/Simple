#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/money/pos/catalog/pos_before_wake.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/catalog/pos_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {pos_before_wake, pos_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&pos_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {pos_lock, pos_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&pos_catalog, lock, POS_CLOCK_WAKE), "");
}

CTEST_SUITE("pos_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
