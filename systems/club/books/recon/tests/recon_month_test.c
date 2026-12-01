#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/recon/tests/rcfx.h"

static rcfx_world_t g_world;

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    recon_member_t member = rcfx_member(match, kind, ref, amount);
    return rcfx_add(&g_world, &member);
}

static uint8_t reason(uint32_t match, uint8_t why, int64_t amount) {
    recon_member_t member = rcfx_reason(match, why, amount);
    return rcfx_add(&g_world, &member);
}

static recon_transit_t transit(const char *month) {
    recon_transit_t out;
    memset(&out, 0xFF, sizeof out);
    if (!recon_transit(&g_world.recon, &g_world.book, &g_world.ledger, rcfx_day(month), &out)) out.count = 999;
    return out;
}

static void t_money_of_another_month_than_the_match_or_the_next_is_refused(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -1000), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-12-03", 300), 2);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-09-30", 300), 3);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-11-30", 400), 4);
    CHECK_EQ_U64(test, rcfx_cash(&g_world, "2026-12-01", LEDGER_IN, 300), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -1000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_LINE, 2, 300), RECON_REJECT_SPAN);
    CHECK_EQ_U64(test, add(1, RECON_LINE, 3, 300), RECON_REJECT_SPAN);
    CHECK_EQ_U64(test, add(1, RECON_CASH, 1, 300), RECON_REJECT_SPAN);
    CHECK_EQ_U64(test, add(1, RECON_LINE, 4, 400), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 1)->month_day, rcfx_day("2026-10-01"));
}

static bool payout_out(void) {
    return rcfx_setup(&g_world) && rcfx_line(&g_world, RCFX_WALLET, "2026-10-31", -70000) == 1 &&
           rcfx_line(&g_world, RCFX_MAIN, "2026-11-02", 70000) == 2 && add(0, RECON_LINE, 1, -70000) == RCFX_ACCEPTED &&
           reason(1, RECON_REASON_OWN_TRANSFER, 70000) == RCFX_ACCEPTED;
}

static void t_a_payout_in_transit_until_its_other_side_is_matched(ctest_t *test) {
    recon_open_t open;
    CHECK(test, payout_out());
    CHECK_EQ_U64(test, transit("2026-10-01").count, 1);
    CHECK_EQ_I64(test, transit("2026-10-15").euro_cents, -70000);
    CHECK(test, recon_line_matched(&g_world.recon, &g_world.book, 1));
    CHECK(test, recon_month_open_money(&g_world.recon, &g_world.book, &g_world.ledger, rcfx_day("2026-10-01"), &open));
    CHECK_EQ_U64(test, open.lines, 0);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 2, 70000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, RECON_REASON_OWN_TRANSFER, -70000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, transit("2026-10-01").count, 0);
    CHECK_EQ_I64(test, transit("2026-10-01").euro_cents, 0);
    CHECK_EQ_U64(test, transit("2026-11-01").count, 0);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 2, "Other account"), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, transit("2026-10-01").count, 1);
}

static void t_each_counterpart_closes_one_transfer_only(ctest_t *test) {
    CHECK(test, payout_out());
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_WALLET, "2026-10-30", -70000), 3);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 3, -70000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, RECON_REASON_OWN_TRANSFER, 70000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, transit("2026-10-01").count, 2);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 2, 70000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(3, RECON_REASON_OWN_TRANSFER, -70000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, transit("2026-10-01").count, 1);
    CHECK_EQ_I64(test, transit("2026-10-01").euro_cents, -70000);
    CHECK_EQ_U64(test, transit("2026-11-01").count, 0);
    CHECK_EQ_U64(test, transit("2026-11-01").reserved, 0);
}

static bool october_matches(void) {
    if (!rcfx_setup(&g_world) || rcfx_line(&g_world, RCFX_MAIN, "2026-10-20", -1000) != 1) return false;
    if (rcfx_line(&g_world, RCFX_MAIN, "2026-11-03", -500) != 2) return false;
    if (rcfx_line(&g_world, RCFX_MAIN, "2026-11-04", -200) != 3) return false;
    if (rcfx_line(&g_world, RCFX_MAIN, "2026-10-22", -600) != 4) return false;
    if (rcfx_cash(&g_world, "2026-10-21", LEDGER_OUT, 400) != 1) return false;
    if (rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 5000, RCFX_EUR) != 1) return false;
    return add(0, RECON_LINE, 1, -1000) == RCFX_ACCEPTED && add(0, RECON_LINE, 2, -500) == RCFX_ACCEPTED &&
           rcfx_close_month(&g_world, "2026-10-01");
}

static void t_a_closed_month_refuses_new_members(ctest_t *test) {
    CHECK(test, october_matches());
    CHECK_EQ_U64(test, add(0, RECON_LINE, 4, -600), RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, add(0, RECON_CASH, 1, -400), RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 1000), RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_FEE, 1000), RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, add(1, RECON_LINE, 3, -200), RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, add(2, RECON_LINE, 4, -1), RECON_REJECT_SPAN);
    CHECK_EQ_U64(test, add(2, RECON_INVOICE, 1, 500), RCFX_ACCEPTED);
    CHECK(test, rcfx_reopen_month(&g_world, "2026-10-01"));
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 1000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_CASH, 1, -400), RCFX_ACCEPTED);
}

static void t_a_closed_month_refuses_dissolving(ctest_t *test) {
    CHECK(test, october_matches());
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 1, "Wrong"), RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 2, "Wrong"), RCFX_ACCEPTED);
    CHECK(test, rcfx_reopen_month(&g_world, "2026-10-01"));
    CHECK_EQ_U64(test, add(1, RECON_LINE, 3, -200), RCFX_ACCEPTED);
    CHECK(test, rcfx_close_month(&g_world, "2026-10-01"));
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 1, "Wrong"), RECON_REJECT_CLOSED);
    CHECK(test, rcfx_reopen_month(&g_world, "2026-10-01"));
    CHECK_EQ_U64(test, add(0, RECON_CASH, 1, -400), RCFX_ACCEPTED);
    CHECK(test, rcfx_close_month(&g_world, "2026-10-01"));
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 3, "Wrong"), RECON_REJECT_CLOSED);
}

static bool open_money_world(void) {
    if (!rcfx_setup(&g_world)) return false;
    if (rcfx_line(&g_world, RCFX_MAIN, "2026-10-02", -1000) != 1) return false;
    if (rcfx_line(&g_world, RCFX_MAIN, "2026-10-03", 2500) != 2) return false;
    if (rcfx_line(&g_world, RCFX_MAIN, "2026-10-04", -300) != 3) return false;
    if (rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -900) != 4 || !rcfx_void_line(&g_world, 4)) return false;
    if (rcfx_line(&g_world, RCFX_MAIN, "2026-11-05", -800) != 5) return false;
    rcfx_cash(&g_world, "2026-10-06", LEDGER_OUT, 120);
    rcfx_cash(&g_world, "2026-10-07", LEDGER_OUT, 340);
    rcfx_cash(&g_world, "2026-10-08", LEDGER_IN, 990);
    rcfx_cash(&g_world, "2026-10-09", LEDGER_OUT, 50);
    rcfx_void_cash(&g_world, 4);
    return add(0, RECON_LINE, 1, -1000) == RCFX_ACCEPTED && reason(1, RECON_REASON_FEE, 1000) == RCFX_ACCEPTED &&
           add(0, RECON_LINE, 3, -300) == RCFX_ACCEPTED && add(0, RECON_CASH, 1, -120) == RCFX_ACCEPTED &&
           reason(3, RECON_REASON_FEE, 120) == RCFX_ACCEPTED;
}

static void t_open_money_counts_what_is_not_matched(ctest_t *test) {
    recon_open_t open;
    CHECK(test, open_money_world());
    CHECK(test, recon_month_open_money(&g_world.recon, &g_world.book, &g_world.ledger, rcfx_day("2026-10-31"), &open));
    CHECK_EQ_U64(test, open.lines, 2);
    CHECK_EQ_I64(test, open.lines_cents, 2800);
    CHECK_EQ_U64(test, open.first_line, 2);
    CHECK_EQ_U64(test, open.entries, 1);
    CHECK_EQ_I64(test, open.entries_cents, 340);
    CHECK_EQ_U64(test, open.first_entry, 2);
    CHECK_EQ_U64(test, recon_month_unbalanced(&g_world.recon, rcfx_day("2026-10-01")), 1);
    CHECK_EQ_U64(test, recon_month_unbalanced(&g_world.recon, rcfx_day("2026-11-01")), 0);
    CHECK(test, !recon_month_open_money(&g_world.recon, &g_world.book, &g_world.ledger, 5, &open));
}

static bool reasons_world(void) {
    recon_member_t pay = rcfx_reason(3, RECON_REASON_UNDOCUMENTED, 8000);
    recon_member_t purchase = rcfx_reason(4, RECON_REASON_UNDOCUMENTED, 1000);
    uint32_t entry;
    if (!rcfx_setup(&g_world)) return false;
    for (entry = 1; entry <= 4; entry++) rcfx_cash(&g_world, "2026-10-10", LEDGER_OUT, 8000);
    pay.undocumented = RECON_UNDOCUMENTED_SHIFT_PAY;
    pay.night = rcfx_day("2026-10-10");
    pay.payee = 31;
    purchase.undocumented = RECON_UNDOCUMENTED_PURCHASE;
    return rcfx_line(&g_world, RCFX_MAIN, "2026-10-11", -30) == 1 &&
           rcfx_line(&g_world, RCFX_MAIN, "2026-11-11", -45) == 2 &&
           add(0, RECON_LINE, 1, -30) == RCFX_ACCEPTED && reason(1, RECON_REASON_FEE, 30) == RCFX_ACCEPTED &&
           add(0, RECON_LINE, 2, -45) == RCFX_ACCEPTED && reason(2, RECON_REASON_FEE, 45) == RCFX_ACCEPTED &&
           add(0, RECON_CASH, 1, -8000) == RCFX_ACCEPTED && rcfx_add(&g_world, &pay) == RCFX_ACCEPTED &&
           add(0, RECON_CASH, 2, -1000) == RCFX_ACCEPTED && rcfx_add(&g_world, &purchase) == RCFX_ACCEPTED &&
           add(0, RECON_CASH, 3, -20) == RCFX_ACCEPTED && reason(5, RECON_REASON_FEE, 10) == RCFX_ACCEPTED;
}

static int64_t reason_sum(const char *month, uint8_t why, uint8_t undocumented) {
    int64_t sum = -1;
    if (!recon_reason_sum(&g_world.recon, rcfx_day(month), why, undocumented, &sum)) return -2;
    return sum;
}

static void t_reason_sums_take_live_balanced_matches_of_the_month(ctest_t *test) {
    CHECK(test, reasons_world());
    CHECK_EQ_I64(test, reason_sum("2026-10-01", RECON_REASON_FEE, 0), 30);
    CHECK_EQ_I64(test, reason_sum("2026-11-01", RECON_REASON_FEE, 0), 45);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_ALL), 9000);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_SHIFT_PAY), 8000);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_OTHER), 0);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 3, "Not shift pay"), RCFX_ACCEPTED);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_ALL), 1000);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", RECON_REASON_FEE, RECON_UNDOCUMENTED_PURCHASE), -2);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", RECON_REASONS + 1, 0), -2);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", RECON_REASON_UNDOCUMENTED, 4), -2);
}

CTEST_SUITE("recon_month",
    {"money_of_another_month_than_the_match_or_the_next_is_refused",
     t_money_of_another_month_than_the_match_or_the_next_is_refused},
    {"a_payout_in_transit_until_its_other_side_is_matched", t_a_payout_in_transit_until_its_other_side_is_matched},
    {"each_counterpart_closes_one_transfer_only", t_each_counterpart_closes_one_transfer_only},
    {"a_closed_month_refuses_new_members", t_a_closed_month_refuses_new_members},
    {"a_closed_month_refuses_dissolving", t_a_closed_month_refuses_dissolving},
    {"open_money_counts_what_is_not_matched", t_open_money_counts_what_is_not_matched},
    {"reason_sums_take_live_balanced_matches_of_the_month", t_reason_sums_take_live_balanced_matches_of_the_month})
