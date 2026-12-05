#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/venue/calendar/catalog/calendar_before_wake.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/calendar/catalog/calendar_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {calendar_before_wake, calendar_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&calendar_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {calendar_lock, calendar_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&calendar_catalog, lock, CALENDAR_CLOCK_WAKE), "");
}

CTEST_SUITE("calendar_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
