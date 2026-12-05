#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/money/bank/catalog/bank_before_wake.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/catalog/bank_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {bank_before_wake, bank_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&bank_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {bank_lock, bank_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&bank_catalog, lock, BANK_CLOCK_WAKE), "");
}

CTEST_SUITE("bank_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
