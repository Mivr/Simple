#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

static const char before_books[] =
    "Month 2026-08: before the books (the first account opened in 2026-10); nothing to check.\n";

static const char empty_month[] =
    "Month 2026-11: open, not ready (4 steps open; closing is possible from 2026-12-08).\n"
    "1 statements: open (target 2026-12-03). wallet-eur: no statement from 2026-11-01; the reader submits it with "
    "books.submit_statement.\n"
    "2 fiscal: done.\n"
    "3 invoices: done.\n"
    "4 bank_matched: done.\n"
    "5 cash: not yet (target 2026-12-09). No count on or after 2026-11-30; use cash.count.\n"
    "6 shifts: done.\n"
    "7 paper_invoices_scanned: open (target 2026-12-05). Confirm when every paper invoice of 2026-11 is scanned.\n"
    "8 undocumented_reviewed: not yet (target 2026-12-09). Review with pnl view real, then confirm.\n"
    "9 package_sent: after closing.\n";

static bool open_world(void) {
    return ctfx_open(ctfx_local("2026-12-06", 10, 0)) &&
           ctfx_account("wallet-eur", CTFX_EUR, "BG18XMPL91550123456789", "2026-10-01") == 1;
}

static void t_a_month_before_the_books_has_nothing_to_check(ctest_t *test) {
    CHECK(test, open_world());
    CHECK_EQ_STR(test, ctfx_ok("get_month_status", "{\"month\":\"2026-08\"}"), before_books);
}

static void t_the_default_month_is_the_previous_one(ctest_t *test) {
    const char *text;
    CHECK(test, open_world());
    text = ctfx_ok("get_month_status", "{}");
    CHECK_EQ_STR(test, ctfx_tail(text, empty_month), ctfx_tail(empty_month, text));
    CHECK_EQ_U64(test, ctfx_rows(text), 10);
}

static void t_a_missing_month_end_slice_is_an_error(ctest_t *test) {
    CHECK(test, open_world());
    CHECK(test, ctfx_bind_without(MONTHEND_SLICE));
    CHECK_EQ_STR(test, ctfx_error("get_month_status", "{}"), "the month-end tools are not available.\n");
}

CTEST_SUITE("closetool_status", {"a_month_before_the_books_has_nothing_to_check", t_a_month_before_the_books_has_nothing_to_check},
            {"the_default_month_is_the_previous_one", t_the_default_month_is_the_previous_one},
            {"a_missing_month_end_slice_is_an_error", t_a_missing_month_end_slice_is_an_error})
