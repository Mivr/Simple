#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/money/money/catalog/money_before_wake.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/catalog/money_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {money_before_wake, money_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&money_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {money_lock, money_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&money_catalog, lock, MONEY_CLOCK_WAKE), "");
}

CTEST_SUITE("money_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
