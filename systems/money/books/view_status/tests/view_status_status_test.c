#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_status/tests/view_status_bench.h"

static const char empty_books[] =
    "Month 2026-11: open, not ready (7 steps open; closing is possible from 2026-12-08).\n"
    "1 statements: open (target 2026-12-03). No bank account is registered for 2026-11; use books.set_account.\n"
    "2 fiscal: not yet (target 2026-12-08). No fiscal device is registered for 2026-11; use monthend.set_device.\n"
    "3 invoices: done.\n"
    "4 bank_matched: not yet (target 2026-12-09). No bank account is registered for 2026-11; use books.set_account.\n"
    "5 cash: not yet (target 2026-12-09). No count on or after 2026-11-30; use cash.count.\n"
    "6 shifts: open (target 2026-12-05). No shift with a person is recorded for 2026-11; use shifts.assign.\n"
    "7 paper_invoices_scanned: open (target 2026-12-05). Confirm when every paper invoice of 2026-11 is scanned.\n"
    "8 undocumented_reviewed: not yet (target 2026-12-09). Review with pnl view real, then confirm.\n"
    "9 package_sent: after closing.\n";

static bool world(void) {
    status_account_seed wallet = {.label = "wallet-eur", .opened = "2026-10-01", .currency = STATUS_EUR};
    if (!status_open()) return false;
    status_set_now("2026-12-06", 36000);
    return status_account(&wallet) == 1;
}

static void t_a_month_with_nothing_registered_is_not_done(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    CHECK(test, status_open());
    status_set_now("2026-12-06", 36000);
    CHECK_EQ_STR(test, status_says(&answered, ""), empty_books);
}

static void t_a_month_before_the_books_has_nothing_to_check(ctest_t *test) {
    books_answered answered = status_read("2026-08-01");
    CHECK(test, world());
    CHECK_EQ_STR(test, status_says(&answered, ""),
                 "Month 2026-08: before the books (the first account opened in 2026-10); nothing to check.\n");
}

static void t_an_account_without_a_statement_names_its_gap(ctest_t *test) {
    books_answered answered = status_read("2026-11-01");
    CHECK(test, world());
    CHECK_EQ_STR(test, status_row(status_says(&answered, ""), 1),
                 "1 statements: open (target 2026-12-03). wallet-eur: no statement from 2026-11-01; the reader submits "
                 "it with books.submit_statement.");
}

CTEST_SUITE("view_status_status",
            {"a_month_with_nothing_registered_is_not_done", t_a_month_with_nothing_registered_is_not_done},
            {"a_month_before_the_books_has_nothing_to_check", t_a_month_before_the_books_has_nothing_to_check},
            {"an_account_without_a_statement_names_its_gap", t_an_account_without_a_statement_names_its_gap})
