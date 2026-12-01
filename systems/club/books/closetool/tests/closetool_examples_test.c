#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

static const char status_example[] =
    "Month 2026-11: open, not ready (7 steps open; closing is possible from 2026-12-08).\n"
    "1 statements: open (target 2026-12-03). wallet-eur: statement 14 has no file; use books.submit_statement with "
    "statement_id 14 and file_id.\n"
    "2 fiscal: not yet (target 2026-12-08). bar-1: no payments printed report yet.\n"
    "3 invoices: done.\n"
    "4 bank_matched: not yet (target 2026-12-09). 23 lines, 1406.12 EUR unmatched; first line 802. Use "
    "books.suggest.\n"
    "5 cash: not yet (target 2026-12-09). 31 entries taken out, 2310.00 EUR not explained; first entry 1290. Use "
    "books.suggest with source cash.\n"
    "6 shifts: open (target 2026-12-05). A fiscal device outside the mirror was in use (door-1); check its nights, "
    "then waive with a note.\n"
    "7 paper_invoices_scanned: open (target 2026-12-05). Confirm when every paper invoice of 2026-11 is scanned.\n"
    "8 undocumented_reviewed: not yet (target 2026-12-09). Review with pnl view real, then confirm.\n"
    "9 package_sent: after closing.\n";

static const char waive_shifts[] =
    "{\"month\":\"2026-11\",\"item\":\"shifts\",\"mark\":\"waive\",\"note\":\"Nights of door-1 checked by hand\"}";

static const char waive_example[] =
    "Waived shifts of 2026-11: Nights of door-1 checked by hand.\n"
    "6 shifts: waived. Waived by Ana Petrova on 2026-12-06: Nights of door-1 checked by hand.\n";

static const char devices_example[] =
    "Devices: 2.\n"
    "Device 1 bar-1 | daisy | bar | pos 2 | serial XB000101 | memory 50000101 | in use 2025-06-01 to now\n"
    "  2026-10: payments printed (file 1290, checked), vat printed (file 1291, checked)\n"
    "  2026-11: payments missing, vat printed (file 1403, 2 figures to check)\n"
    "  2026-12: payments missing, vat missing\n"
    "Device 2 door-1 | datecs | door | not mirrored | serial XD000201 | memory 02000201 | in use 2026-02-01 to now\n"
    "  2026-10: payments Z sum Z 160-190 (31), vat Z sum Z 160-190 (31)\n"
    "  2026-11: payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30)\n"
    "  2026-12: payments missing, vat missing\n";

static const char add_bar_two[] =
    "{\"label\":\"bar-2\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"pos\",\"pos_register\":3,"
    "\"serial\":\"XB000102\",\"fiscal_memory\":\"50000102\",\"from_date\":\"2026-12-01\"}";

static const char added_bar_two[] =
    "Added device 3 bar-2.\n"
    "Device 3 bar-2 | daisy | bar | pos 3 | serial XB000102 | memory 50000102 | in use 2026-12-01 to now\n";

static const char submit_payments[] =
    "{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"payments\",\"figures\":{\"cash\":2104.50,\"card\":3310.20,"
    "\"total\":5414.70,\"storno\":12.00},\"file_id\":1402,\"checked\":true}";

static const char bar_block[] =
    "Bar:\n"
    "  bar-1 (daisy, pos 2): payments printed (file 1402, checked), vat printed (file 1403, 2 figures to check).\n"
    "  cash: reports 2104.50, receipts 2104.50, difference 0.00\n"
    "  card: reports 3310.20, receipts 3295.20, difference 15.00\n"
    "  other: reports 0.00, receipts 0.00, difference 0.00\n"
    "  total: reports 5414.70, receipts 5399.70, difference 15.00\n"
    "  storno: reports 12.00, receipts 12.00, difference 0.00\n"
    "  group_a: reports 210.30, receipts 210.30, difference 0.00\n"
    "  group_b: reports 5204.40, receipts 5189.40, difference 15.00\n"
    "  group_v: reports 0.00, receipts 0.00, difference 0.00\n"
    "  group_g: reports 0.00, receipts 0.00, difference 0.00\n"
    "  vat: report 867.40, from the groups 867.40\n"
    "  differences above 1.00 EUR: card 15.00, total 15.00, group_b 15.00\n";

static const char fiscal_head[] =
    "Fiscal reports 2026-11: not ok.\n"
    "The VAT split from receipts assumes the tip line is the only group A item.\n"
    "Door:\n"
    "  door-1 (datecs, not mirrored): payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30); printed: none.\n"
    "    payments: cash 1520.40, card 1310.20, other 0.00, total 2830.60, storno 0.00\n"
    "    vat: A 0.00 at 0.00 %, B 2830.60 at 20.00 %, V 0.00 at 20.00 %, G 0.00 at 9.00 %, VAT 471.77\n"
    "    ok\n";

static const char waiting_line[] = "Figures waiting for a person's check: bar-1 vat: group_a, group_b.\n";

static char g_expected[8192];

static const char *joined(const char *first, const char *second, const char *third) {
    size_t used = 0;
    const char *parts[3] = {first, second, third};
    size_t part, position;
    for (part = 0; part < 3; part++) {
        for (position = 0; parts[part][position] != 0 && used + 1u < sizeof g_expected; position++) {
            g_expected[used++] = parts[part][position];
        }
    }
    g_expected[used] = 0;
    return g_expected;
}

static void same(ctest_t *test, const char *got, const char *want) {
    CHECK_EQ_STR(test, ctfx_tail(got, want), ctfx_tail(want, got));
}

static void t_status_and_waiver_examples_are_exact(ctest_t *test) {
    CHECK(test, ctfx_november());
    same(test, ctfx_ok("get_month_status", "{\"month\":\"2026-11\"}"), status_example);
    same(test, ctfx_ok("confirm_month_item", waive_shifts), waive_example);
    CHECK_EQ_STR(test, ctfx_ok("confirm_month_item", waive_shifts),
                 "Unchanged.\n6 shifts: waived. Waived by Ana Petrova on 2026-12-06: Nights of door-1 checked by "
                 "hand.\n");
}

static void t_device_examples_are_exact(ctest_t *test) {
    CHECK(test, ctfx_november());
    same(test, ctfx_ok("list_fiscal_devices", "{}"), devices_example);
    same(test, ctfx_ok("set_fiscal_device", add_bar_two), added_bar_two);
}

static void t_report_and_fiscal_examples_are_exact(ctest_t *test) {
    CHECK(test, ctfx_november());
    same(test, ctfx_ok("submit_fiscal_report", submit_payments),
         joined("Recorded the payments report (printed) of bar-1 for 2026-11.\n", bar_block, ""));
    same(test, ctfx_ok("get_fiscal_month", "{\"month\":\"2026-11\"}"), joined(fiscal_head, bar_block, waiting_line));
    same(test, ctfx_ok("submit_fiscal_report", submit_payments),
         joined("Unchanged: the payments report (printed) of bar-1 for 2026-11 is already recorded.\n", bar_block,
                ""));
}

CTEST_SUITE("closetool_examples", {"status_and_waiver_examples_are_exact", t_status_and_waiver_examples_are_exact},
            {"device_examples_are_exact", t_device_examples_are_exact},
            {"report_and_fiscal_examples_are_exact", t_report_and_fiscal_examples_are_exact})
