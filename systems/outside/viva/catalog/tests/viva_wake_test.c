#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/outside/viva/catalog/viva_before_wake.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/catalog/viva_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {viva_before_wake, viva_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&viva_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {viva_lock, viva_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&viva_catalog, lock, VIVA_CLOCK_WAKE), "");
}

CTEST_SUITE("viva_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
