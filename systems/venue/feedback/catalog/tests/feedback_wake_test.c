#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/venue/feedback/catalog/feedback_before_wake.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/catalog/feedback_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {feedback_before_wake, feedback_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&feedback_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {feedback_lock, feedback_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&feedback_catalog, lock, FEEDBACK_CLOCK_WAKE), "");
}

CTEST_SUITE("feedback_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
