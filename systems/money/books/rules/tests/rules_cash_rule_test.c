#include "ctest/ctest.h"
#include "systems/money/books/rules/tests/rules_world.h"

static bool supplies(int32_t first, int32_t second) {
    rules_world_reset();
    if (rules_world_cash("2026-11-20", -3000, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES) != 1) return false;
    if (rules_world_invoice(first, INVOICES_KIND_INVOICE, "S1", NULL) != 1) return false;
    if (rules_world_invoice(second, INVOICES_KIND_INVOICE, "S2", NULL) != 2) return false;
    return world_link_cash(1, 1) && world_link_cash(2, 1);
}

static void t_linked_invoices_that_sum_to_the_entry_are_certain(ctest_t *test) {
    CHECK(test, supplies(1000, 2000));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_CASH),
                 "C1: certain R8 cash entry linked to invoices = invoices 1+2 open 3000 | cash 1;\n");
    CHECK(test, supplies(1000, 1500));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_CASH), "C1: none\n");
    CHECK(test, supplies(1000, 2000));
    CHECK_EQ_U64(test, rules_world_invoice(3000, INVOICES_KIND_PROFORMA, "S3", NULL), 3);
    CHECK(test, world_link_cash(3, 1));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_CASH), "C1: none\n");
}

static void t_a_correction_is_a_certain_count_difference(ctest_t *test) {
    rules_world_reset();
    CHECK_EQ_U64(test, rules_world_cash("2026-11-21", -450, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION),
                 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_CASH), "C1: certain R9 cash correction = reason count_difference | cash 1;\n");
    CHECK_EQ_U64(test, rules_world_cash("2026-11-21", -450, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION),
                 2);
    CHECK_EQ_STR(test, world_item(2, BOOKS_FROM_CASH), "C2: none\n");
}

static void t_a_staff_advance_without_invoices_is_shift_pay(ctest_t *test) {
    uint8_t transfer = LEDGER_SHARED_KIND_TRANSFER, advance = LEDGER_SHARED_CATEGORY_STAFF_ADVANCE;
    rules_world_reset();
    CHECK_EQ_U64(test, rules_world_cash("2026-11-22", -6000, transfer, advance), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_CASH),
                 "C1: maybe R9 staff advance = reason undocumented shift_pay night 2026-11-22 | cash 1;\n");
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_INVOICE, "T1", NULL), 1);
    CHECK(test, world_link_cash(1, 1));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_CASH), "C1: none\n");
    CHECK_EQ_U64(test, rules_world_invoice(5000, INVOICES_KIND_INVOICE, "T2", NULL), 2);
    CHECK(test, world_link_cash(2, 1));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_CASH),
                 "C1: certain R8 cash entry linked to invoices = invoices 1+2 open 6000 | cash 1;\n");
}

static bool scattered_lines(void) {
    rules_world_reset();
    if (rules_world_account("bank-a", BOOKS_ACCOUNT_BANK, WORLD_EUR) != 1) return false;
    if (rules_world_account("bank-b", BOOKS_ACCOUNT_BANK, WORLD_EUR) != 2) return false;
    if (rules_world_line(2, "2026-11-10", -991, WORLD_KIND_TRANSFER_OUT) != 1) return false;
    if (rules_world_line(2, "2026-11-05", -992, WORLD_KIND_TRANSFER_OUT) != 2) return false;
    if (rules_world_line(1, "2026-11-05", -993, WORLD_KIND_TRANSFER_OUT) != 3) return false;
    if (rules_world_line(1, "2026-12-01", -994, WORLD_KIND_TRANSFER_OUT) != 4) return false;
    return rules_world_line(1, "2026-10-31", -995, WORLD_KIND_TRANSFER_OUT) == 5;
}

static void t_lines_come_by_day_then_account_inside_the_range(ctest_t *test) {
    rules_range all = rules_world_month("2026-11-01", 0, BOOKS_FROM_BANK);
    rules_range second = rules_world_month("2026-11-01", 2, BOOKS_FROM_BANK);
    rules_range unset = rules_world_month("2026-11-01", 0, 0);
    CHECK(test, scattered_lines());
    CHECK_EQ_STR(test, world_items(&all), "3 items, 0 certain\nL3: none\nL2: none\nL1: none\n");
    CHECK_EQ_STR(test, world_items(&second), "2 items, 0 certain\nL2: none\nL1: none\n");
    CHECK_EQ_STR(test, world_items(&unset), "3 items, 0 certain\nL3: none\nL2: none\nL1: none\n");
}

static void t_equal_lines_keep_their_statement_order(ctest_t *test) {
    rules_range all = rules_world_month("2026-11-01", 0, BOOKS_FROM_BANK);
    CHECK(test, scattered_lines());
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-05", -996, WORLD_KIND_TRANSFER_OUT), 6);
    rules_world_book()->lines[5].line.seq = 1;
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-05", -997, WORLD_KIND_TRANSFER_OUT), 7);
    rules_world_book()->lines[6].line.seq = 1;
    CHECK_EQ_STR(test, world_items(&all), "5 items, 0 certain\nL6: none\nL7: none\nL3: none\nL2: none\nL1: none\n");
}

static void t_voided_and_matched_lines_are_not_items(ctest_t *test) {
    rules_range all = rules_world_month("2026-11-01", 0, BOOKS_FROM_BANK);
    CHECK(test, scattered_lines());
    CHECK(test, rules_world_void_line(2));
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-16", -30, WORLD_KIND_FEE), 6);
    CHECK_EQ_STR(test, world_items(&all), "3 items, 1 certain\nL3: none\nL1: none\nL6: certain R3 fee row = reason fee | lines 6;\n");
    CHECK_EQ_U64(test, world_commit(6, BOOKS_FROM_BANK), 1);
    CHECK_EQ_STR(test, world_items(&all), "2 items, 0 certain\nL3: none\nL1: none\n");
}

static void t_cash_items_are_open_outgoing_entries_by_night(ctest_t *test) {
    rules_range cash = rules_world_month("2026-11-01", 0, BOOKS_FROM_CASH);
    uint8_t expense = LEDGER_SHARED_KIND_EXPENSE, supplies_category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    rules_world_reset();
    CHECK_EQ_U64(test, rules_world_cash("2026-11-09", -100, expense, supplies_category), 1);
    CHECK_EQ_U64(test, rules_world_cash("2026-11-03", -200, expense, supplies_category), 2);
    CHECK_EQ_U64(test, rules_world_cash("2026-11-03", 300, LEDGER_SHARED_KIND_INCOME, supplies_category), 3);
    CHECK_EQ_U64(test, rules_world_cash("2026-11-30", -400, LEDGER_SHARED_KIND_CORRECTION, supplies_category), 4);
    CHECK_EQ_U64(test, rules_world_cash("2026-12-01", -500, expense, supplies_category), 5);
    CHECK_EQ_U64(test, rules_world_cash("2026-11-04", -600, expense, supplies_category), 6);
    CHECK(test, rules_world_void_cash(6));
    CHECK_EQ_STR(test, world_items(&cash),
                 "3 items, 1 certain\nC2: none\nC1: none\nC4: certain R9 cash correction = reason count_difference | cash 4;\n");
    CHECK_EQ_U64(test, world_commit(4, BOOKS_FROM_CASH), 1);
    CHECK_EQ_STR(test, world_items(&cash), "2 items, 0 certain\nC2: none\nC1: none\n");
}

CTEST_SUITE("rules_cash_rule",
            {"linked_invoices_that_sum_to_the_entry_are_certain", t_linked_invoices_that_sum_to_the_entry_are_certain},
            {"a_correction_is_a_certain_count_difference", t_a_correction_is_a_certain_count_difference},
            {"a_staff_advance_without_invoices_is_shift_pay", t_a_staff_advance_without_invoices_is_shift_pay},
            {"lines_come_by_day_then_account_inside_the_range", t_lines_come_by_day_then_account_inside_the_range},
            {"equal_lines_keep_their_statement_order", t_equal_lines_keep_their_statement_order},
            {"voided_and_matched_lines_are_not_items", t_voided_and_matched_lines_are_not_items},
            {"cash_items_are_open_outgoing_entries_by_night", t_cash_items_are_open_outgoing_entries_by_night})
