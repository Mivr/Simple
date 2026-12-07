#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    return world_add(&member);
}

static uint8_t reason(uint32_t match, uint8_t why, int64_t amount) {
    books_recon_member_added member = world_reason(match, why, amount);
    return world_add(&member);
}

static recon_in_transit transit(const char *month) {
    recon_in_transit out;
    memset(&out, 0xFF, sizeof out);
    if (!recon_transit(world_book(), recon_world_day(month), &out)) out.count = 999;
    return out;
}

static bool open_money(int32_t day, recon_open *open) {
    if (!recon_open_cash(world_book(), world_reads()->ledger, day, open)) return false;
    for (uint32_t line = 1; line <= world_lines(); line++) {
        recon_line facts = world_line_facts(line);
        if (!recon_open_line(world_book(), &facts, open)) return false;
    }
    return true;
}

static void t_money_of_another_month_than_the_match_or_the_next_is_refused(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -1000), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-12-03", 300), 2);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-09-30", 300), 3);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-11-30", 400), 4);
    CHECK_EQ_U64(test, world_cash("2026-12-01", LEDGER_SHARED_IN, 300), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -1000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_LINE, 2, 300), BOOKS_RECON_REJECT_SPAN);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_LINE, 3, 300), BOOKS_RECON_REJECT_SPAN);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_CASH, 1, 300), BOOKS_RECON_REJECT_SPAN);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_LINE, 4, 400), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->month_day, recon_world_day("2026-10-01"));
}

static bool payout_out(void) {
    world_setup();
    return world_line(WORLD_WALLET, "2026-10-31", -70000) == 1 && world_line(WORLD_MAIN, "2026-11-02", 70000) == 2 &&
           add(0, BOOKS_MEMBER_LINE, 1, -70000) == WORLD_ACCEPTED &&
           reason(1, BOOKS_REASON_OWN_TRANSFER, 70000) == WORLD_ACCEPTED;
}

static void t_a_payout_in_transit_until_its_other_side_is_matched(ctest_t *test) {
    recon_open open;
    recon_line facts;
    CHECK(test, payout_out());
    CHECK_EQ_U64(test, transit("2026-10-01").count, 1);
    CHECK_EQ_I64(test, transit("2026-10-15").euro_cents, -70000);
    facts = world_line_facts(1);
    CHECK(test, recon_line_matched(world_book(), &facts));
    CHECK(test, open_money(recon_world_day("2026-10-01"), &open));
    CHECK_EQ_U64(test, open.lines, 0);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, 70000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, BOOKS_REASON_OWN_TRANSFER, -70000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, transit("2026-10-01").count, 0);
    CHECK_EQ_I64(test, transit("2026-10-01").euro_cents, 0);
    CHECK_EQ_U64(test, transit("2026-11-01").count, 0);
    CHECK_EQ_U64(test, world_dissolve(2, "Other account"), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, transit("2026-10-01").count, 1);
}

static void t_each_counterpart_closes_one_transfer_only(ctest_t *test) {
    CHECK(test, payout_out());
    CHECK_EQ_U64(test, world_line(WORLD_WALLET, "2026-10-30", -70000), 3);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 3, -70000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, BOOKS_REASON_OWN_TRANSFER, 70000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, transit("2026-10-01").count, 2);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, 70000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(3, BOOKS_REASON_OWN_TRANSFER, -70000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, transit("2026-10-01").count, 1);
    CHECK_EQ_I64(test, transit("2026-10-01").euro_cents, -70000);
    CHECK_EQ_U64(test, transit("2026-11-01").count, 0);
    CHECK_EQ_U64(test, transit("2026-11-01").reserved, 0);
}

static bool october_matches(void) {
    world_setup();
    if (world_line(WORLD_MAIN, "2026-10-20", -1000) != 1) return false;
    if (world_line(WORLD_MAIN, "2026-11-03", -500) != 2) return false;
    if (world_line(WORLD_MAIN, "2026-11-04", -200) != 3) return false;
    if (world_line(WORLD_MAIN, "2026-10-22", -600) != 4) return false;
    if (world_cash("2026-10-21", LEDGER_SHARED_OUT, 400) != 1) return false;
    if (world_invoice(INVOICES_KIND_INVOICE, 5000, WORLD_EUR) != 1) return false;
    return add(0, BOOKS_MEMBER_LINE, 1, -1000) == WORLD_ACCEPTED && add(0, BOOKS_MEMBER_LINE, 2, -500) == WORLD_ACCEPTED &&
           recon_world_close_month("2026-10-01");
}

static void t_a_closed_month_refuses_new_members(ctest_t *test) {
    CHECK(test, october_matches());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 4, -600), BOOKS_RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, 1, -400), BOOKS_RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 1000), BOOKS_RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_FEE, 1000), BOOKS_RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_LINE, 3, -200), BOOKS_RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, add(2, BOOKS_MEMBER_LINE, 4, -1), BOOKS_RECON_REJECT_SPAN);
    CHECK_EQ_U64(test, add(2, BOOKS_MEMBER_INVOICE, 1, 500), WORLD_ACCEPTED);
    CHECK(test, world_reopen_month("2026-10-01"));
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 1000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, 1, -400), WORLD_ACCEPTED);
}

static void t_a_closed_month_refuses_dissolving(ctest_t *test) {
    CHECK(test, october_matches());
    CHECK_EQ_U64(test, world_dissolve(1, "Wrong"), BOOKS_RECON_REJECT_CLOSED);
    CHECK_EQ_U64(test, world_dissolve(2, "Wrong"), WORLD_ACCEPTED);
    CHECK(test, world_reopen_month("2026-10-01"));
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_LINE, 3, -200), WORLD_ACCEPTED);
    CHECK(test, recon_world_close_month("2026-10-01"));
    CHECK_EQ_U64(test, world_dissolve(1, "Wrong"), BOOKS_RECON_REJECT_CLOSED);
    CHECK(test, world_reopen_month("2026-10-01"));
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, 1, -400), WORLD_ACCEPTED);
    CHECK(test, recon_world_close_month("2026-10-01"));
    CHECK_EQ_U64(test, world_dissolve(3, "Wrong"), BOOKS_RECON_REJECT_CLOSED);
}

static bool open_money_lines(void) {
    world_setup();
    if (world_line(WORLD_MAIN, "2026-10-02", -1000) != 1) return false;
    if (world_line(WORLD_MAIN, "2026-10-03", 2500) != 2) return false;
    if (world_line(WORLD_MAIN, "2026-10-04", -300) != 3) return false;
    if (world_line(WORLD_MAIN, "2026-10-05", -900) != 4 || !world_void_line(4)) return false;
    return world_line(WORLD_MAIN, "2026-11-05", -800) == 5;
}

static bool open_money_world(void) {
    if (!open_money_lines()) return false;
    world_cash("2026-10-06", LEDGER_SHARED_OUT, 120);
    world_cash("2026-10-07", LEDGER_SHARED_OUT, 340);
    world_cash("2026-10-08", LEDGER_SHARED_IN, 990);
    world_cash("2026-10-09", LEDGER_SHARED_OUT, 50);
    world_void_cash(4);
    return add(0, BOOKS_MEMBER_LINE, 1, -1000) == WORLD_ACCEPTED && reason(1, BOOKS_REASON_FEE, 1000) == WORLD_ACCEPTED &&
           add(0, BOOKS_MEMBER_LINE, 3, -300) == WORLD_ACCEPTED && add(0, BOOKS_MEMBER_CASH, 1, -120) == WORLD_ACCEPTED &&
           reason(3, BOOKS_REASON_FEE, 120) == WORLD_ACCEPTED;
}

static void t_open_money_counts_what_is_not_matched(ctest_t *test) {
    recon_open open;
    recon_line unknown;
    CHECK(test, open_money_world());
    CHECK(test, open_money(recon_world_day("2026-10-31"), &open));
    CHECK_EQ_U64(test, open.lines, 2);
    CHECK_EQ_I64(test, open.lines_cents, 2800);
    CHECK_EQ_U64(test, open.first_line, 2);
    CHECK_EQ_U64(test, open.entries, 1);
    CHECK_EQ_I64(test, open.entries_cents, 340);
    CHECK_EQ_U64(test, open.first_entry, 2);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-10-01")), 1);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-11-01")), 0);
    CHECK(test, !open_money(5, &open));
    unknown = world_line_facts(99);
    CHECK(test, open_money(recon_world_day("2026-10-01"), &open));
    CHECK(test, !recon_open_line(world_book(), &unknown, &open));
}

static bool fee_matches(void) {
    world_setup();
    for (uint32_t entry = 1; entry <= 4; entry++) world_cash("2026-10-10", LEDGER_SHARED_OUT, 8000);
    return world_line(WORLD_MAIN, "2026-10-11", -30) == 1 && world_line(WORLD_MAIN, "2026-11-11", -45) == 2 &&
           add(0, BOOKS_MEMBER_LINE, 1, -30) == WORLD_ACCEPTED && reason(1, BOOKS_REASON_FEE, 30) == WORLD_ACCEPTED &&
           add(0, BOOKS_MEMBER_LINE, 2, -45) == WORLD_ACCEPTED && reason(2, BOOKS_REASON_FEE, 45) == WORLD_ACCEPTED;
}

static bool reasons_world(void) {
    books_recon_member_added pay = world_reason(3, BOOKS_REASON_UNDOCUMENTED, 8000);
    books_recon_member_added purchase = world_reason(4, BOOKS_REASON_UNDOCUMENTED, 1000);
    pay.undocumented = BOOKS_UNDOCUMENTED_SHIFT_PAY;
    pay.night = recon_world_day("2026-10-10");
    pay.payee = 31;
    purchase.undocumented = BOOKS_UNDOCUMENTED_PURCHASE;
    return fee_matches() && add(0, BOOKS_MEMBER_CASH, 1, -8000) == WORLD_ACCEPTED && world_add(&pay) == WORLD_ACCEPTED &&
           add(0, BOOKS_MEMBER_CASH, 2, -1000) == WORLD_ACCEPTED && world_add(&purchase) == WORLD_ACCEPTED &&
           add(0, BOOKS_MEMBER_CASH, 3, -20) == WORLD_ACCEPTED && reason(5, BOOKS_REASON_FEE, 10) == WORLD_ACCEPTED;
}

static int64_t reason_sum(const char *month, uint8_t why, uint8_t undocumented) {
    int64_t sum = -1;
    recon_reason_filter filter = {.reason = why, .undocumented = undocumented};
    if (!recon_reason_sum(world_book(), recon_world_day(month), filter, &sum)) return -2;
    return sum;
}

static void t_reason_sums_take_live_balanced_matches_of_the_month(ctest_t *test) {
    CHECK(test, reasons_world());
    CHECK_EQ_I64(test, reason_sum("2026-10-01", BOOKS_REASON_FEE, 0), 30);
    CHECK_EQ_I64(test, reason_sum("2026-11-01", BOOKS_REASON_FEE, 0), 45);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_ALL), 9000);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_SHIFT_PAY), 8000);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_OTHER), 0);
    CHECK_EQ_U64(test, world_dissolve(3, "Not shift pay"), WORLD_ACCEPTED);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_ALL), 1000);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", BOOKS_REASON_FEE, BOOKS_UNDOCUMENTED_PURCHASE), -2);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", BOOKS_REASON_MAX + 1, 0), -2);
    CHECK_EQ_I64(test, reason_sum("2026-10-01", BOOKS_REASON_UNDOCUMENTED, 4), -2);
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
