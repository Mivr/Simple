#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/venue/people/catalog/people_before_wake.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/catalog/people_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {people_before_wake, people_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&people_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {people_lock, people_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&people_catalog, lock, PEOPLE_CLOCK_WAKE), "");
}

CTEST_SUITE("people_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
