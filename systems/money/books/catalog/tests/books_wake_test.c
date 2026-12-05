#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/money/books/catalog/books_before_wake.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/catalog/books_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {books_before_wake, books_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&books_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {books_lock, books_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&books_catalog, lock, BOOKS_CLOCK_WAKE), "");
}

CTEST_SUITE("books_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
