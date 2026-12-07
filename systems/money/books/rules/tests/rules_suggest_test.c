#include "ctest/ctest.h"
#include "systems/money/books/rules/tests/rules_world.h"

static const char bank_main_suggestions[] =
    "13 items, 4 certain\n"
    "L1: certain R1 own transfer = line 2 | lines 1,2;\n"
    "L3: maybe R1 own transfer = line 4 | lines 4,3; maybe R1 own transfer = line 5 | lines 3,5;\n"
    "L7: certain R2 cash deposit = cash 1 | lines 7 | cash 1;\n"
    "L8: maybe R2 cash withdrawal = cash 2 | lines 8 | cash 2; maybe R2 cash withdrawal = cash 3 | lines 8 | cash 3;\n"
    "L9: certain R3 fee row = reason fee | lines 9;\n"
    "L10: maybe R3 fee row = reason fee | lines 10;\n"
    "L11: certain R5 payment request by IBAN = request 1 | lines 11;\n"
    "L12: maybe R5 payment request by IBAN = request 2 | lines 12; maybe R5 payment request by IBAN = request 3 | lines 12;\n"
    "L13: maybe R6 invoice by IBAN = invoices 1 open 24580 | lines 13;\n"
    "L14: maybe R6 invoice by IBAN = invoices 2+4 open 10000 | lines 14;\n"
    "L15: maybe R7 invoice number in the reference = invoices 5 open 3300 | lines 15;\n"
    "L16: none\n"
    "L6: maybe R1 in transit = reason own_transfer | lines 6;\n";

static const char wallet_suggestions[] =
    "5 items, 3 certain\n"
    "L2: certain R1 own transfer = line 1 | lines 1,2;\n"
    "L17: certain R4 card settlement = reason card_income night 2026-11-07 | lines 17;\n"
    "L4: maybe R1 own transfer = line 3 | lines 4,3;\n"
    "L5: maybe R1 own transfer = line 3 | lines 3,5;\n"
    "L18: certain R4 card settlement = reason card_income night 2026-11-24 | lines 18;\n";

static const char cash_suggestions[] =
    "5 items, 2 certain\n"
    "C1: none\n"
    "C4: certain R8 cash entry linked to invoices = invoices 6+7 open 3000 | cash 4;\n"
    "C5: certain R9 cash correction = reason count_difference | cash 5;\n"
    "C6: maybe R9 staff advance = reason undocumented shift_pay night 2026-11-22 | cash 6;\n"
    "C7: none\n";

static const char bank_main_after[] =
    "9 items, 0 certain\n"
    "L3: maybe R1 own transfer = line 4 | lines 4,3; maybe R1 own transfer = line 5 | lines 3,5;\n"
    "L8: maybe R2 cash withdrawal = cash 2 | lines 8 | cash 2; maybe R2 cash withdrawal = cash 3 | lines 8 | cash 3;\n"
    "L10: maybe R3 fee row = reason fee | lines 10;\n"
    "L12: maybe R5 payment request by IBAN = request 2 | lines 12; maybe R5 payment request by IBAN = request 3 | lines 12;\n"
    "L13: maybe R6 invoice by IBAN = invoices 1 open 24580 | lines 13;\n"
    "L14: maybe R6 invoice by IBAN = invoices 2+4 open 10000 | lines 14;\n"
    "L15: maybe R7 invoice number in the reference = invoices 5 open 3300 | lines 15;\n"
    "L16: none\n"
    "L6: maybe R1 in transit = reason own_transfer | lines 6;\n";

static void t_every_rule_gives_its_candidates(ctest_t *test) {
    rules_range bank_main = rules_world_month("2026-11-01", 1, BOOKS_FROM_BANK);
    rules_range wallet = rules_world_month("2026-11-01", 2, BOOKS_FROM_BANK);
    rules_range cash_out = rules_world_month("2026-11-01", 0, BOOKS_FROM_CASH);
    CHECK(test, world_old_month());
    CHECK_EQ_STR(test, world_items(&bank_main), bank_main_suggestions);
    CHECK_EQ_STR(test, world_items(&wallet), wallet_suggestions);
    CHECK_EQ_STR(test, world_items(&cash_out), cash_suggestions);
}

static void t_apply_takes_the_first_certain_applicable_candidate(ctest_t *test) {
    rules_range bank = rules_world_month("2026-11-01", 0, BOOKS_FROM_BANK);
    rules_range cash_out = rules_world_month("2026-11-01", 0, BOOKS_FROM_CASH);
    CHECK(test, world_old_month());
    CHECK_EQ_STR(test, world_apply(&bank), "L1 R1 L2 R1 L17 R4 L7 R2 L9 R3 L11 R5 L18 R4 ");
    CHECK_EQ_STR(test, world_apply(&cash_out), "C4 R8 C5 R9 ");
}

static void t_the_plans_of_the_certain_suggestions_balance(ctest_t *test) {
    CHECK(test, world_old_month());
    CHECK_EQ_STR(test, world_plan(1, BOOKS_FROM_BANK), "line 1 50000, line 2 -50000");
    CHECK_EQ_STR(test, world_plan(2, BOOKS_FROM_BANK), "line 1 50000, line 2 -50000");
    CHECK_EQ_STR(test, world_plan(17, BOOKS_FROM_BANK), "line 17 120000, reason -120000");
    CHECK_EQ_STR(test, world_plan(7, BOOKS_FROM_BANK), "line 7 30000, cash 1 -30000");
    CHECK_EQ_STR(test, world_plan(9, BOOKS_FROM_BANK), "line 9 -30, reason 30");
    CHECK_EQ_STR(test, world_plan(11, BOOKS_FROM_BANK), "line 11 -2500, request 1 2500");
    CHECK_EQ_STR(test, world_plan(18, BOOKS_FROM_BANK), "line 18 8800, reason -8800");
    CHECK_EQ_STR(test, world_plan(4, BOOKS_FROM_CASH), "cash 4 -3000, invoice 6 1000, invoice 7 2000");
    CHECK_EQ_STR(test, world_plan(5, BOOKS_FROM_CASH), "cash 5 -450, reason 450");
    CHECK_EQ_STR(test, world_plan(16, BOOKS_FROM_BANK), "no candidate");
}

static void t_applied_suggestions_leave_the_open_items(ctest_t *test) {
    static const uint32_t bank_items[] = {1, 17, 7, 9, 11, 18};
    rules_range bank_main = rules_world_month("2026-11-01", 1, BOOKS_FROM_BANK);
    rules_range bank = rules_world_month("2026-11-01", 0, BOOKS_FROM_BANK);
    rules_range cash_out = rules_world_month("2026-11-01", 0, BOOKS_FROM_CASH);
    CHECK(test, world_old_month());
    for (uint32_t position = 0; position < sizeof bank_items / sizeof bank_items[0]; position++) {
        CHECK_EQ_U64(test, world_commit(bank_items[position], BOOKS_FROM_BANK), position + 1u);
    }
    CHECK_EQ_U64(test, world_commit(4, BOOKS_FROM_CASH), 7);
    CHECK_EQ_U64(test, world_commit(5, BOOKS_FROM_CASH), 8);
    CHECK_EQ_STR(test, world_items(&bank_main), bank_main_after);
    CHECK_EQ_STR(test, world_apply(&bank), "");
    CHECK_EQ_STR(test, world_apply(&cash_out), "");
}

CTEST_SUITE("rules_suggest", {"every_rule_gives_its_candidates", t_every_rule_gives_its_candidates},
            {"apply_takes_the_first_certain_applicable_candidate", t_apply_takes_the_first_certain_applicable_candidate},
            {"the_plans_of_the_certain_suggestions_balance", t_the_plans_of_the_certain_suggestions_balance},
            {"applied_suggestions_leave_the_open_items", t_applied_suggestions_leave_the_open_items})
