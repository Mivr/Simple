#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

static const char waive_payments[] =
    "{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"waive\",\"device\":\"bar-1\",\"kind\":\"payments\",\"note\":"
    "\"Paper roll lost\"}";
static const char withdraw_payments[] =
    "{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"withdraw\",\"device\":\"bar-1\",\"kind\":\"payments\"}";
static const char waive_wallet[] =
    "{\"month\":\"2026-11\",\"item\":\"statements\",\"mark\":\"waive\",\"account\":\"wallet-eur\",\"note\":\"Bank sends "
    "it late\"}";
static const char paper[] = "{\"month\":\"2026-11\",\"item\":\"paper_invoices_scanned\"}";
static const char paper_withdraw[] = "{\"month\":\"2026-11\",\"item\":\"paper_invoices_scanned\",\"mark\":\"withdraw\"}";
static const char package[] = "{\"month\":\"2026-11\",\"item\":\"package_sent\"}";

static void t_a_device_waiver_with_kind_and_its_withdrawal(ctest_t *test) {
    CHECK(test, ctfx_november());
    CHECK_EQ_STR(test, ctfx_ok("confirm_month_item", waive_payments),
                 "Waived fiscal of 2026-11 for bar-1 (payments report): Paper roll lost.\n"
                 "2 fiscal: waived. Waived for bar-1 (payments report) by Ana Petrova on 2026-12-06: Paper roll lost.\n");
    CHECK_EQ_STR(test, ctfx_ok("confirm_month_item", withdraw_payments),
                 "Withdrew the waiver of fiscal of 2026-11 for bar-1 (payments report).\n"
                 "2 fiscal: not yet (target 2026-12-08). bar-1: no payments printed report yet.\n");
    CHECK_EQ_STR(test, ctfx_error("confirm_month_item", withdraw_payments),
                 "Refused: fiscal has no confirmation or waiver to withdraw; nothing changed.\n");
}

static void t_an_account_waiver_leaves_the_other_accounts_open(ctest_t *test) {
    CHECK(test, ctfx_november());
    CHECK_EQ_STR(test, ctfx_ok("confirm_month_item", waive_wallet),
                 "Waived statements of 2026-11 for wallet-eur: Bank sends it late.\n"
                 "1 statements: open (target 2026-12-03). old-bank: no statement from 2026-11-01; the reader submits "
                 "it with books.submit_statement. Waived for wallet-eur by Ana Petrova on 2026-12-06: Bank sends it "
                 "late.\n");
    CHECK_EQ_STR(test, ctfx_row(ctfx_ok("get_month_status", "{}"), 0),
                 "Month 2026-11: open, not ready (7 steps open; closing is possible from 2026-12-08).");
}

static void t_confirm_and_withdraw_a_manual_step(ctest_t *test) {
    CHECK(test, ctfx_november());
    CHECK_EQ_STR(test, ctfx_ok("confirm_month_item", paper),
                 "Confirmed paper_invoices_scanned of 2026-11.\n"
                 "7 paper_invoices_scanned: done (confirmed by Ana Petrova on 2026-12-06).\n");
    CHECK_EQ_STR(test, ctfx_ok("confirm_month_item", paper),
                 "Unchanged.\n7 paper_invoices_scanned: done (confirmed by Ana Petrova on 2026-12-06).\n");
    CHECK_EQ_STR(test, ctfx_ok("confirm_month_item", paper_withdraw),
                 "Withdrew the confirmation of paper_invoices_scanned of 2026-11.\n7 paper_invoices_scanned: open "
                 "(target 2026-12-05). Confirm when every paper invoice of 2026-11 is scanned.\n");
    CHECK_EQ_STR(test, ctfx_row(ctfx_ok("get_month_status", "{}"), 7),
                 "7 paper_invoices_scanned: open (target 2026-12-05). Confirm when every paper invoice of 2026-11 is "
                 "scanned.");
}

static void t_closed_and_open_months_refuse_with_their_words(ctest_t *test) {
    CHECK(test, ctfx_november());
    CHECK_EQ_STR(test, ctfx_error("confirm_month_item", package),
                 "Refused: 2026-11 is not closed; package_sent is confirmed after closing. Nothing changed.\n");
    CHECK(test, ctfx_close_month("2026-10-01", ctfx_local("2026-11-09", 12, 0)));
    CHECK_EQ_STR(test, ctfx_error("confirm_month_item", "{\"month\":\"2026-10\",\"item\":\"paper_invoices_scanned\"}"),
                 "Refused: 2026-10 is closed; only package_sent can be confirmed. Nothing changed.\n");
    CHECK_EQ_STR(test, ctfx_ok("confirm_month_item", "{\"month\":\"2026-10\",\"item\":\"package_sent\"}"),
                 "Confirmed package_sent of 2026-10.\n"
                 "9 package_sent: done (confirmed by Ana Petrova on 2026-12-06).\n");
}

static void t_rejections_and_lost_submits(ctest_t *test) {
    CHECK(test, ctfx_november());
    ctfx_forge_rejection(MONTHEND_MARK, MONTHEND_REJECT_FULL);
    CHECK_EQ_STR(test, ctfx_error("confirm_month_item", paper),
                 "Refused: the month-end store is full (240 months, 2048 marks or 512 classes); nothing changed.\n");
    ctfx_forge_rejection(MONTHEND_MARK, MONTHEND_REJECT_UNKNOWN);
    CHECK_EQ_STR(test, ctfx_error("confirm_month_item", paper),
                 "Refused: the account or device is not known; nothing changed.\n");
    ctfx_forge_rejection(MONTHEND_MARK, MONTHEND_REJECT_BAD_MONTH);
    CHECK_EQ_STR(test, ctfx_error("confirm_month_item", paper), "Refused: 2026-11 has not started yet; nothing changed.\n");
    ctfx_forge_rejection(0, 0);
    ctfx_fail_submit(1);
    CHECK_EQ_STR(test, ctfx_error("confirm_month_item", paper), "Not recorded: the change could not be recorded.\n");
    ctfx_forge_silence(MONTHEND_MARK);
    CHECK_EQ_STR(test, ctfx_ok("confirm_month_item", paper),
                 "Unchanged.\n7 paper_invoices_scanned: open (target 2026-12-05). Confirm when every paper invoice of "
                 "2026-11 is scanned.\n");
}

CTEST_SUITE("closetool_confirm",
            {"a_device_waiver_with_kind_and_its_withdrawal", t_a_device_waiver_with_kind_and_its_withdrawal},
            {"an_account_waiver_leaves_the_other_accounts_open", t_an_account_waiver_leaves_the_other_accounts_open},
            {"confirm_and_withdraw_a_manual_step", t_confirm_and_withdraw_a_manual_step},
            {"closed_and_open_months_refuse_with_their_words", t_closed_and_open_months_refuse_with_their_words},
            {"rejections_and_lost_submits", t_rejections_and_lost_submits})
