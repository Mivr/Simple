#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/money/invoices/catalog/invoices_before_wake.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/catalog/invoices_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {invoices_before_wake, invoices_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&invoices_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {invoices_lock, invoices_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&invoices_catalog, lock, INVOICES_CLOCK_WAKE), "");
}

CTEST_SUITE("invoices_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
