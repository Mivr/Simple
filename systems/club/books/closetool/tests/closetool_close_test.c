#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

static const char november[] = "{\"month\":\"2026-11\"}";

static const char closed_example[] =
    "Closed 2026-11.\n"
    "Figures stored: bank net 329.58 EUR; cash net 812.50 EUR; invoices 10840.20 EUR; receipts 25930.10 EUR; fiscal "
    "25930.10 EUR; undocumented 2344.50 EUR; shift pay 3940.00 EUR.\n"
    "Build the package with the pack program, send it, then confirm package_sent.\n";

static const char manifest_example[] =
    "Package 2026-11\n"
    "Closed 2026-12-09 18:40 by Ana Petrova (close 1).\n"
    "Figures: bank net 329.58 EUR; cash net 812.50 EUR; invoices 10840.20 EUR; receipts 25930.10 EUR; fiscal 25930.10 "
    "EUR.\n"
    "Part files: 146 files.\n"
    "Part bank_lines: 160 lines, in 6210.00 EUR, out -5880.42 EUR, all matched.\n"
    "Part fiscal: 4 rows.\n"
    "Part purchases: 142 invoices, gross 10840.20 EUR.\n"
    "Part cash: 96 entries, 30 counts, cash without documents -2344.50 EUR.\n"
    "Account 1 pay-old | EUR | IBAN LT123500010001234567 | statements 13 | closing 0.00 EUR on 2026-11-30\n"
    "Account 2 wallet-eur | EUR | IBAN BG18XMPL91550123456789 | statements 14 | closing 3120.55 EUR on 2026-11-30\n"
    "Device 1 bar-1 | daisy | bar | pos 2 | payments printed (file 1402, checked), vat printed (file 1403, checked)\n"
    "Device 2 door-1 | datecs | door | not mirrored | payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30)\n"
    "Waived: shifts by Ana Petrova on 2026-12-06: Nights of door-1 checked by hand.\n"
    "In transit: none.\n"
    "Staff schedule and hours: labour export.\n";

static const char reopen_args[] = "{\"month\":\"2026-11\",\"reason\":\"Late supplier invoice found\"}";

static const char reopened_example[] =
    "Reopened 2026-11 (reopen 1): Late supplier invoice found.\n"
    "The package of 2026-11 is out of date: fix the books, close the month again and send the new package.\n";

static void same(ctest_t *test, const char *got, const char *want) {
    CHECK_EQ_STR(test, ctfx_tail(got, want), ctfx_tail(want, got));
}

static void t_close_manifest_and_reopen_examples_are_exact(ctest_t *test) {
    CHECK(test, ctfx_package_ready());
    same(test, ctfx_ok("get_month_status", november),
         "Month 2026-11: open, ready to close.\n"
         "1 statements: done.\n2 fiscal: done.\n3 invoices: done.\n4 bank_matched: done.\n5 cash: done.\n"
         "6 shifts: waived. Waived by Ana Petrova on 2026-12-06: Nights of door-1 checked by hand.\n"
         "7 paper_invoices_scanned: done (confirmed by Ana Petrova on 2026-12-06).\n"
         "8 undocumented_reviewed: done (confirmed by Ana Petrova on 2026-12-06).\n"
         "9 package_sent: after closing.\n");
    same(test, ctfx_ok("close_month", november), closed_example);
    same(test, ctfx_ok("export_month", "{\"month\":\"2026-11\",\"part\":\"manifest\"}"), manifest_example);
    same(test, ctfx_ok("reopen_month", reopen_args), reopened_example);
    CHECK_EQ_STR(test, ctfx_error("export_month", "{\"month\":\"2026-11\",\"part\":\"manifest\"}"),
                 "Refused: 2026-11 is not closed; close it first.\n");
}

static void t_close_refuses_in_contract_order(ctest_t *test) {
    CHECK(test, ctfx_package_ready());
    CHECK_EQ_STR(test, ctfx_error("close_month", "{\"month\":\"2024-01\"}"),
                 "Refused: 2024-01 is before the books; nothing changed.\n");
    ctfx_set_now(ctfx_local("2026-12-07", 23, 59));
    CHECK_EQ_STR(test, ctfx_error("close_month", november),
                 "Refused: 2026-11 can be closed from 2026-12-08; nothing changed.\n");
    CHECK_EQ_STR(test, ctfx_error("reopen_month", reopen_args), "Refused: 2026-11 is not closed; nothing changed.\n");
    ctfx_set_now(ctfx_local("2026-12-08", 0, 0));
    CHECK(test, ctfx_ok("close_month", november)[0] == 'C');
    CHECK_EQ_STR(test, ctfx_error("close_month", november), "Refused: 2026-11 is already closed; nothing changed.\n");
    CHECK(test, ctfx_november());
    ctfx_set_now(ctfx_local("2026-12-09", 10, 0));
    CHECK_EQ_STR(test, ctfx_error("close_month", november),
                 "Refused: 2026-11 is not ready: statements, fiscal, bank_matched, cash, shifts, paper_invoices_scanned, "
                 "undocumented_reviewed. Nothing changed.\n");
}

static void t_close_and_reopen_report_rejections_and_lost_submits(ctest_t *test) {
    uint32_t before;
    CHECK(test, ctfx_package_ready());
    ctfx_forge_rejection(MONTHEND_CLOSE, MONTHEND_REJECT_TOO_EARLY);
    CHECK_EQ_STR(test, ctfx_error("close_month", november),
                 "Refused: 2026-11 can be closed from 2026-12-08; nothing changed.\n");
    ctfx_forge_rejection(MONTHEND_CLOSE, MONTHEND_REJECT_FULL);
    CHECK_EQ_STR(test, ctfx_error("close_month", november),
                 "Refused: the month-end store is full (240 months, 2048 marks or 512 classes); nothing changed.\n");
    ctfx_forge_rejection(0, 0);
    ctfx_fail_submit(1);
    CHECK_EQ_STR(test, ctfx_error("close_month", november), "Not closed: the change could not be recorded.\n");
    ctfx_forge_silence(MONTHEND_CLOSE);
    CHECK_EQ_STR(test, ctfx_error("close_month", november), "Not closed: the change could not be recorded.\n");
    ctfx_forge_silence(0);
    CHECK(test, ctfx_ok("close_month", november)[0] == 'C');
    ctfx_fail_submit(1);
    CHECK_EQ_STR(test, ctfx_error("reopen_month", reopen_args), "Not reopened: the change could not be recorded.\n");
    ctfx_forge_rejection(MONTHEND_REOPEN, MONTHEND_REJECT_NOT_CLOSED);
    CHECK_EQ_STR(test, ctfx_error("reopen_month", reopen_args), "Refused: 2026-11 is not closed; nothing changed.\n");
    ctfx_forge_rejection(MONTHEND_REOPEN, 77);
    CHECK_EQ_STR(test, ctfx_error("reopen_month", reopen_args),
                 "Refused: the change is not valid (reason 77); nothing changed.\n");
    ctfx_forge_rejection(0, 0);
    before = ctfx_submits();
    CHECK_EQ_STR(test, ctfx_error("reopen_month", "{\"month\":\"2026-10\",\"reason\":\"x\"}"),
                 "Refused: 2026-10 is not closed; nothing changed.\n");
    CHECK_EQ_U64(test, ctfx_submits(), before);
}

static void t_a_second_close_counts_and_reports_changed_figures(ctest_t *test) {
    CHECK(test, ctfx_package_ready());
    CHECK(test, ctfx_ok("close_month", november)[0] == 'C');
    CHECK(test, ctfx_ok("reopen_month", reopen_args)[0] == 'R');
    CHECK(test, ctfx_ok("close_month", november)[0] == 'C');
    CHECK_EQ_STR(test, ctfx_row(ctfx_ok("get_month_status", november), 0),
                 "Month 2026-11: closed on 2026-12-09 18:40 by Ana Petrova (closed 2 times).");
    CHECK(test, ctfx_cash("2026-11-20", 500, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, NULL) != 0);
    CHECK_EQ_STR(test, ctfx_row(ctfx_ok("get_month_status", november), 0),
                 "Month 2026-11: closed on 2026-12-09 18:40 by Ana Petrova (closed 2 times). Figures changed since: "
                 "cash net.");
}

CTEST_SUITE("closetool_close",
            {"close_manifest_and_reopen_examples_are_exact", t_close_manifest_and_reopen_examples_are_exact},
            {"close_refuses_in_contract_order", t_close_refuses_in_contract_order},
            {"close_and_reopen_report_rejections_and_lost_submits",
             t_close_and_reopen_report_rejections_and_lost_submits},
            {"a_second_close_counts_and_reports_changed_figures", t_a_second_close_counts_and_reports_changed_figures})
