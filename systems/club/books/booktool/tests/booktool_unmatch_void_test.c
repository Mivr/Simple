#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

static bool small_books(void) {
    if (!btfx_match_world()) return false;
    if (btfx_line(1, "2026-11-03", -2000, 1) != 1 || btfx_line(1, "2026-11-04", 3000, 2) != 2) return false;
    if (btfx_line(2, "2026-11-05", -1000, 3) != 3 || btfx_line(1, "2026-10-20", -700, 4) != 4) return false;
    if (btfx_settle(1, RECON_REASON_FEE) != 1) return false;
    if (btfx_cash("2026-11-05", 1500, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_OPERATIONS, "Shop") != 1) {
        return false;
    }
    if (btfx_cash("2026-11-06", 2500, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, NULL) != 2) {
        return false;
    }
    if (btfx_cash("2026-11-07", 900, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, "Kiosk") != 3) {
        return false;
    }
    if (!btfx_void_cash(3)) return false;
    return btfx_settle(4, RECON_REASON_FEE) == 2 && btfx_close_month("2026-10-01");
}

static const char cash_voided[] = "Cash 3 | night 2026-11-07 | out 9.00 EUR | supplies | Kiosk | voided\n";

static const char *const k_listings[][2] = {
    {"{\"month\":\"2026-11\",\"status\":\"all\"}",
     "Bank lines 2026-11: 3 lines, in 30.00 EUR, out -30.00 EUR; unmatched 2, 40.00 EUR.\n"
     "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | matched (match 1)\n"
     "Line 2 | 2026-11-04 | bank-main | 30.00 EUR | transfer_in | unmatched\n"
     "Line 3 | 2026-11-05 | wallet-eur | -10.00 EUR | fee | unmatched\n"},
    {"{\"month\":\"2026-11\",\"status\":\"matched\",\"account\":\"1\"}",
     "Bank lines 2026-11 of bank-main: 2 lines, in 30.00 EUR, out -20.00 EUR; unmatched 1, 30.00 EUR.\n"
     "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | matched (match 1)\n"},
    {"{\"from_date\":\"2026-10-15\",\"to_date\":\"2026-11-04\",\"offset\":1}",
     "Bank lines 2026-10-15 to 2026-11-04: 3 lines, in 30.00 EUR, out -27.00 EUR; unmatched 1, 30.00 EUR.\n"
     "No unmatched lines.\n"},
    {"{\"month\":\"2026-11\",\"account\":\"bank-leva\"}",
     "Bank lines 2026-11 of bank-leva: 0 lines, in 0.00 EUR, out 0.00 EUR; unmatched 0, 0.00 EUR.\n"
     "No unmatched lines.\n"},
    {"{\"month\":\"2026-11\",\"source\":\"cash\",\"status\":\"all\"}",
     "Cash entries 2026-11: 2 entries, in 25.00 EUR, out -15.00 EUR; unexplained 2, 40.00 EUR.\n"
     "Cash 1 | night 2026-11-05 | out 15.00 EUR | operations | Shop | unmatched\n"
     "Cash 2 | night 2026-11-06 | in 25.00 EUR | operations | (none) | unmatched\n"
     "Cash 3 | night 2026-11-07 | out 9.00 EUR | supplies | Kiosk | voided\n"},
    {"{\"month\":\"2026-11\",\"source\":\"cash\",\"status\":\"matched\"}",
     "Cash entries 2026-11: 2 entries, in 25.00 EUR, out -15.00 EUR; unexplained 2, 40.00 EUR.\n"
     "Cash 3 | night 2026-11-07 | out 9.00 EUR | supplies | Kiosk | voided\n"},
    {"{\"month\":\"2026-11\",\"source\":\"cash\",\"offset\":5}",
     "Cash entries 2026-11: 2 entries, in 25.00 EUR, out -15.00 EUR; unexplained 2, 40.00 EUR.\n"
     "No unmatched entries.\n"},
};

static void t_lines_filter_by_status_source_range_and_offset(ctest_t *test) {
    size_t position;
    CHECK(test, small_books());
    for (position = 0; position < sizeof k_listings / sizeof k_listings[0]; position++) {
        CHECK_EQ_STR(test, btfx_ok("list_bank_lines", k_listings[position][0]), k_listings[position][1]);
    }
    CHECK_EQ_STR(test, btfx_row(k_listings[4][1], 3), btfx_row(cash_voided, 0));
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

static void t_void_is_refused_for_a_matched_line(ctest_t *test) {
    CHECK(test, small_books());
    CHECK_EQ_STR(test, btfx_error("void_bank_entry", "{\"line_id\":1,\"void_reason\":\"duplicate\"}"),
                 "Refused: line 1 is in match 1; dissolve it with unmatch first. Nothing changed.\n");
    CHECK_EQ_STR(test, btfx_error("void_bank_entry", "{\"line_id\":4,\"void_reason\":\"duplicate\"}"),
                 "Refused: line 4 is in match 2; dissolve it with unmatch first. Nothing changed.\n");
    CHECK_EQ_STR(test, btfx_error("void_bank_entry", "{\"statement_id\":2,\"void_reason\":\"wrong_import\"}"),
                 "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n");
    CHECK_EQ_STR(test, btfx_error("dissolve_match", "{\"match_id\":2,\"why\":\"wrong\"}"),
                 "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n");
    btfx_fail_submit(1);
    CHECK_EQ_STR(test, btfx_error("dissolve_match", "{\"match_id\":1,\"why\":\"wrong\"}"),
                 "Not dissolved: the change could not be recorded.\n");
    btfx_fail_submit(1);
    CHECK_EQ_STR(test, btfx_error("void_bank_entry", "{\"line_id\":2,\"void_reason\":\"other\"}"),
                 "Not voided: the change could not be recorded.\n");
    btfx_fail_submit(0);
    CHECK_EQ_STR(test, btfx_ok("void_bank_entry", "{\"line_id\":2,\"void_reason\":\"other\"}"),
                 "Voided line 2 (other).\n"
                 "Line 2 | 2026-11-04 | bank-main | 30.00 EUR | transfer_in | voided (other)\n");
}

static void t_a_dissolved_line_can_be_voided(ctest_t *test) {
    CHECK(test, small_books());
    CHECK_EQ_STR(test, btfx_ok("dissolve_match", "{\"match_id\":1,\"why\":\"wrong\"}"),
                 "Dissolved match 1.\n"
                 "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | unmatched\n"
                 "Reason fee 20.00 EUR\n");
    CHECK_EQ_STR(test, btfx_error("dissolve_match", "{\"match_id\":1,\"why\":\"wrong\"}"),
                 "Refused: match 1 is already dissolved; nothing changed.\n");
    CHECK_EQ_STR(test, btfx_ok("void_bank_entry", "{\"line_id\":1,\"void_reason\":\"duplicate\"}"),
                 "Voided line 1 (duplicate).\n"
                 "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | voided (duplicate)\n");
    CHECK_EQ_STR(test, btfx_error("void_bank_entry", "{\"line_id\":1,\"void_reason\":\"other\"}"),
                 "Refused: line 1 is already voided; nothing changed.\n");
    CHECK_EQ_STR(test, btfx_ok("list_bank_lines", "{\"month\":\"2026-11\",\"status\":\"matched\"}"),
                 "Bank lines 2026-11: 2 lines, in 30.00 EUR, out -10.00 EUR; unmatched 2, 40.00 EUR.\n"
                 "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | voided (duplicate)\n");
}

static void t_void_takes_a_statement_with_its_lines(ctest_t *test) {
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_line(2, "2026-11-05", -1000, 1), 1);
    CHECK_EQ_U64(test, btfx_line(2, "2026-11-06", 1000, 2), 2);
    CHECK_EQ_STR(test, btfx_ok("void_bank_entry", "{\"statement_id\":2,\"void_reason\":\"wrong_import\"}"),
                 "Voided statement 2 of wallet-eur, 2026-09-01 to 2026-12-31, and its 2 lines (wrong_import).\n");
    CHECK_EQ_STR(test, btfx_error("void_bank_entry", "{\"statement_id\":2,\"void_reason\":\"wrong_import\"}"),
                 "Refused: statement 2 is already voided; nothing changed.\n");
    CHECK_EQ_STR(test, btfx_ok("list_bank_lines", "{\"month\":\"2026-11\"}"),
                 "Bank lines 2026-11: 0 lines, in 0.00 EUR, out 0.00 EUR; unmatched 0, 0.00 EUR.\n"
                 "No unmatched lines.\n");
}

static void t_lines_are_cut_at_the_budget(ctest_t *test) {
    const char *answer;
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_lines_on(1, btfx_day("2026-11-01"), 30, 600, -40, 500), 600);
    answer = btfx_ok("list_bank_lines", "{\"month\":\"2026-11\"}");
    CHECK_EQ_U64(test, btfx_rows(answer), 374);
    CHECK_EQ_STR(test, btfx_row(answer, 0),
                 "Bank lines 2026-11: 600 lines, in 0.00 EUR, out -240.00 EUR; unmatched 600, 240.00 EUR.");
    CHECK_EQ_STR(test, btfx_row(answer, 372), "Line 349 | 2026-11-19 | bank-main | -0.40 EUR | fee | unmatched");
    CHECK_EQ_STR(test, btfx_row(answer, 373), "228 more not shown; call again with offset 372.");
    answer = btfx_ok("list_bank_lines", "{\"month\":\"2026-11\",\"offset\":372}");
    CHECK_EQ_U64(test, btfx_rows(answer), 229);
    CHECK_EQ_STR(test, btfx_row(answer, 228), "Line 600 | 2026-11-30 | bank-main | -0.40 EUR | fee | unmatched");
}

CTEST_SUITE("booktool_unmatch_void",
            {"lines_filter_by_status_source_range_and_offset", t_lines_filter_by_status_source_range_and_offset},
            {"void_is_refused_for_a_matched_line", t_void_is_refused_for_a_matched_line},
            {"a_dissolved_line_can_be_voided", t_a_dissolved_line_can_be_voided},
            {"void_takes_a_statement_with_its_lines", t_void_takes_a_statement_with_its_lines},
            {"lines_are_cut_at_the_budget", t_lines_are_cut_at_the_budget})
