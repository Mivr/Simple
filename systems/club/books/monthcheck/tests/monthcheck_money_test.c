#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthcheck/tests/mcfx.h"

static mcfx_world_t g_world;
static monthcheck_t g_check;

static const monthcheck_item_t *item(uint8_t kind) {
    return &g_check.items[kind - 1u];
}

static bool check_on(const char *today) {
    return mcfx_check(&g_world, "2026-11-01", today, &g_check);
}

static void t_files_found_by_the_ninth_and_not_read_are_waiting(ctest_t *test) {
    uint32_t waiting;
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK_EQ_U64(test, mcfx_invoice(&g_world, INVOICES_NEW, 0, 0, 0, NULL, "2026-12-10"), 1);
    CHECK(test, check_on("2026-12-12"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->state, MONTHCHECK_DONE);
    waiting = mcfx_invoice(&g_world, INVOICES_UNREADABLE, 0, 0, 0, NULL, "2026-12-09");
    CHECK_EQ_U64(test, mcfx_invoice(&g_world, INVOICES_NEW, 0, 0, 0, NULL, "2026-11-20"), 3);
    CHECK(test, check_on("2026-12-04"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->code, MONTHCHECK_CODE_FILES_WAITING);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->count, 2);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->subject, waiting);
}

static void t_a_read_invoice_of_the_month_with_fields_to_check(ctest_t *test) {
    uint32_t november, october;
    CHECK(test, mcfx_clean_month(&g_world));
    october = mcfx_invoice(&g_world, INVOICES_READ, INVOICES_KIND_INVOICE, 4000, MCFX_EUR, "2026-10-28", "2026-11-02");
    november = mcfx_invoice(&g_world, INVOICES_READ, INVOICES_KIND_INVOICE, 6000, MCFX_EUR, "2026-11-12", "2026-11-13");
    CHECK_EQ_U64(test, october, 1);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->code, MONTHCHECK_CODE_FIELDS_TO_CHECK);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->count, 1);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->subject, november);
    CHECK(test, mcfx_invoice_texts(&g_world, november));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->state, MONTHCHECK_DONE);
}

static void t_an_unmatched_bank_line_of_the_month(ctest_t *test) {
    uint32_t line;
    CHECK(test, mcfx_clean_month(&g_world));
    line = mcfx_line(&g_world, 1, 1, "2026-11-25", -3000);
    CHECK_EQ_U64(test, line, 3);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->code, MONTHCHECK_CODE_LINES_UNMATCHED);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->count, 1);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_BANK_MATCHED)->amount_cents, 3000);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->subject, line);
}

static void t_an_unbalanced_match(ctest_t *test) {
    uint32_t match;
    CHECK(test, mcfx_clean_month(&g_world));
    match = mcfx_match(&g_world, RECON_CASH, 2, 10000, mcfx_day("2026-11-14"));
    CHECK_EQ_U64(test, match, 4);
    CHECK(test, mcfx_reason(&g_world, match, RECON_REASON_OTHER, 0, -4000));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->code, MONTHCHECK_CODE_MATCH_UNBALANCED);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->count, 1);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->subject, match);
    CHECK(test, mcfx_reason(&g_world, match, RECON_REASON_OWNER, 0, -6000));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->state, MONTHCHECK_DONE);
}

static void t_money_matched_as_own_transfer_counts_as_matched(ctest_t *test) {
    uint32_t line, match;
    CHECK(test, mcfx_clean_month(&g_world));
    line = mcfx_line(&g_world, 1, 1, "2026-11-28", -20000);
    match = mcfx_match(&g_world, RECON_LINE, line, -20000, mcfx_day("2026-11-28"));
    CHECK(test, mcfx_reason(&g_world, match, RECON_REASON_OWN_TRANSFER, 0, 20000));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->state, MONTHCHECK_DONE);
}

static void t_a_count_on_or_after_the_last_night_is_needed(ctest_t *test) {
    mcfx_reset(&g_world);
    CHECK(test, mcfx_account(&g_world, "main-eur", MCFX_EUR, "2026-10-01", NULL) == 1);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_CASH)->code, MONTHCHECK_CODE_NO_COUNT);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_CASH)->day, mcfx_day("2026-11-30"));
    CHECK(test, mcfx_count(&g_world, "2026-11-29"));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_CASH)->code, MONTHCHECK_CODE_NO_COUNT);
    CHECK(test, mcfx_count(&g_world, "2026-12-02"));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_CASH)->state, MONTHCHECK_DONE);
}

static void t_cash_taken_out_and_not_explained(ctest_t *test) {
    uint32_t entry, match;
    CHECK(test, mcfx_clean_month(&g_world));
    entry = mcfx_cash(&g_world, "2026-11-20", LEDGER_OUT, 1500);
    CHECK_EQ_U64(test, entry, 3);
    CHECK(test, mcfx_cash(&g_world, "2026-12-01", LEDGER_OUT, 900) == 4);
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_CASH)->code, MONTHCHECK_CODE_CASH_UNMATCHED);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_CASH)->count, 1);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_CASH)->amount_cents, 1500);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_CASH)->subject, entry);
    match = mcfx_match(&g_world, RECON_CASH, entry, -1500, mcfx_day("2026-11-20"));
    CHECK(test, mcfx_reason(&g_world, match, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_SHIFT_PAY, 1500));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_CASH)->state, MONTHCHECK_DONE);
}

static void t_an_item_waiver_closes_the_money_items(ctest_t *test) {
    int64_t decided = mcfx_utc("2026-12-09", MCFX_NOON);
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_cash(&g_world, "2026-11-20", LEDGER_OUT, 1500) == 3);
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_CASH, MONTHEND_WAIVE, 0, 0, decided));
    CHECK(test, check_on("2026-12-09"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_CASH)->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, g_check.ready, 1);
}

CTEST_SUITE("monthcheck_money",
            {"files_found_by_the_ninth_and_not_read_are_waiting", t_files_found_by_the_ninth_and_not_read_are_waiting},
            {"a_read_invoice_of_the_month_with_fields_to_check", t_a_read_invoice_of_the_month_with_fields_to_check},
            {"an_unmatched_bank_line_of_the_month", t_an_unmatched_bank_line_of_the_month},
            {"an_unbalanced_match", t_an_unbalanced_match},
            {"money_matched_as_own_transfer_counts_as_matched", t_money_matched_as_own_transfer_counts_as_matched},
            {"a_count_on_or_after_the_last_night_is_needed", t_a_count_on_or_after_the_last_night_is_needed},
            {"cash_taken_out_and_not_explained", t_cash_taken_out_and_not_explained},
            {"an_item_waiver_closes_the_money_items", t_an_item_waiver_closes_the_money_items})
