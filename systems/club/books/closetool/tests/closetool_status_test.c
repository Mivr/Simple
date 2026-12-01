#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

static const char before_books[] =
    "Month 2026-08: before the books (the first account opened in 2026-10); nothing to check.\n";

static const char empty_month[] =
    "Month 2026-11: open, not ready (6 steps open; closing is possible from 2026-12-08).\n"
    "1 statements: open (target 2026-12-03). wallet-eur: no statement from 2026-11-01; the reader submits it with "
    "books.submit_statement.\n"
    "2 fiscal: not yet (target 2026-12-08). No fiscal device is registered for 2026-11; use monthend.set_device.\n"
    "3 invoices: done.\n"
    "4 bank_matched: done.\n"
    "5 cash: not yet (target 2026-12-09). No count on or after 2026-11-30; use cash.count.\n"
    "6 shifts: open (target 2026-12-05). No shift with a person is recorded for 2026-11; use shifts.assign.\n"
    "7 paper_invoices_scanned: open (target 2026-12-05). Confirm when every paper invoice of 2026-11 is scanned.\n"
    "8 undocumented_reviewed: not yet (target 2026-12-09). Review with pnl view real, then confirm.\n"
    "9 package_sent: after closing.\n";

static const char no_account[] =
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

static void t_a_month_with_nothing_registered_is_not_done(ctest_t *test) {
    const char *text;
    CHECK(test, ctfx_open(ctfx_local("2026-12-06", 10, 0)));
    text = ctfx_ok("get_month_status", "{\"month\":\"2026-11\"}");
    CHECK_EQ_STR(test, ctfx_tail(text, no_account), ctfx_tail(no_account, text));
    CHECK_EQ_U64(test, ctfx_rows(text), 10);
    ctfx_set_now(ctfx_local("2026-12-09", 10, 0));
    CHECK_EQ_STR(test, ctfx_error("close_month", "{\"month\":\"2026-11\"}"),
                 "Refused: 2026-11 is not ready: statements, fiscal, bank_matched, cash, shifts, paper_invoices_scanned, "
                 "undocumented_reviewed. Nothing changed.\n");
}

static void t_a_missing_month_end_slice_is_an_error(ctest_t *test) {
    CHECK(test, open_world());
    CHECK(test, ctfx_bind_without(MONTHEND_SLICE));
    CHECK_EQ_STR(test, ctfx_error("get_month_status", "{}"), "the month-end tools are not available.\n");
}

CTEST_SUITE("closetool_status", {"a_month_before_the_books_has_nothing_to_check", t_a_month_before_the_books_has_nothing_to_check},
            {"the_default_month_is_the_previous_one", t_the_default_month_is_the_previous_one},
            {"a_month_with_nothing_registered_is_not_done", t_a_month_with_nothing_registered_is_not_done},
            {"a_missing_month_end_slice_is_an_error", t_a_missing_month_end_slice_is_an_error})
