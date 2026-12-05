#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/venue/reservations/catalog/reservations_before_wake.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/catalog/reservations_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {reservations_before_wake, reservations_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&reservations_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {reservations_lock, reservations_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&reservations_catalog, lock, RESERVATIONS_CLOCK_WAKE), "");
}

CTEST_SUITE("reservations_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
