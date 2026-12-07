#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/rules/tests/rules_world.h"

static const char supplier_iban[] = "BG95EXMP12341012345678";

static int64_t line_open(void) {
    return rules_open(world_inputs(), BOOKS_MEMBER_LINE, 1);
}

static bool one_line(int64_t cents, uint8_t kind) {
    rules_world_reset();
    if (rules_world_account("bank-a", BOOKS_ACCOUNT_BANK, WORLD_EUR) != 1) return false;
    return rules_world_line(1, "2026-11-16", cents, kind) == 1;
}

static void t_an_allocation_past_the_limit_leaves_nothing_open(ctest_t *test) {
    CHECK(test, one_line(-30, WORLD_KIND_FEE));
    world_matches()->line_allocated[0] = INT64_MAX;
    CHECK_EQ_I64(test, line_open(), 0);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    world_matches()->line_allocated[0] = INT64_MIN;
    CHECK_EQ_I64(test, line_open(), INT64_MAX - 29);
    world_matches()->line_allocated[0] = INT64_MAX - 29;
    CHECK_EQ_I64(test, line_open(), 0);
    world_matches()->line_allocated[0] = INT64_MAX - 30;
    CHECK_EQ_I64(test, line_open(), INT64_MIN + 1);
    CHECK(test, one_line(0, WORLD_KIND_FEE));
    world_matches()->line_allocated[0] = INT64_MIN;
    CHECK_EQ_I64(test, line_open(), 0);
}

static void t_draft_sums_past_the_limit_leave_nothing_open(ctest_t *test) {
    CHECK(test, one_line(-30, WORLD_KIND_FEE));
    world_use_draft(true);
    CHECK(test, world_draft_member(BOOKS_MEMBER_LINE, 1, INT64_MAX));
    CHECK(test, world_draft_member(BOOKS_MEMBER_LINE, 1, INT64_MAX));
    CHECK_EQ_I64(test, line_open(), 0);
    world_draft()->member[1].amount_cents = -1;
    world_matches()->line_allocated[0] = 1;
    CHECK_EQ_I64(test, line_open(), 0);
    world_draft()->count = RECON_DRAFT_MAX + 100u;
    CHECK_EQ_I64(test, line_open(), 0);
    world_draft()->count = 0;
    CHECK_EQ_I64(test, line_open(), -31);
}

static void t_counts_past_their_arrays_are_cut(ctest_t *test) {
    rules_range bank = rules_world_month("2026-11-01", 0, BOOKS_FROM_BANK);
    rules_range cash = rules_world_month("2026-11-01", 0, BOOKS_FROM_CASH);
    CHECK(test, one_line(-30, WORLD_KIND_FEE));
    CHECK_EQ_U64(test, rules_world_cash("2026-11-21", -450, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_SUPPLIES), 1);
    rules_world_book()->n_lines = UINT32_MAX;
    world_ledger()->n_entries = UINT32_MAX;
    world_invoices()->n_records = UINT32_MAX;
    world_bank()->n_requests = UINT32_MAX;
    world_matches()->n_matches = UINT32_MAX;
    CHECK_EQ_STR(test, world_items(&bank), "1 items, 1 certain\nL1: certain R3 fee row = reason fee | lines 1;\n");
    CHECK_EQ_STR(test, world_items(&cash), "1 items, 1 certain\nC1: certain R9 cash correction = reason count_difference | cash 1;\n");
}

static void t_extreme_days_neither_wrap_nor_match(ctest_t *test) {
    rules_range everything = {.from_day = INT32_MIN, .to_day = INT32_MAX, .account = 0, .source = BOOKS_FROM_BANK};
    rules_world_reset();
    CHECK_EQ_U64(test, rules_world_account("bank-a", BOOKS_ACCOUNT_BANK, WORLD_EUR), 1);
    CHECK_EQ_U64(test, rules_world_account("bank-b", BOOKS_ACCOUNT_BANK, WORLD_EUR), 2);
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-04", 500, WORLD_KIND_TRANSFER_IN), 1);
    CHECK_EQ_U64(test, rules_world_line(2, "2026-11-04", -500, WORLD_KIND_TRANSFER_OUT), 2);
    rules_world_book()->lines[0].line.booked_day = INT32_MAX;
    rules_world_book()->lines[1].line.booked_day = INT32_MIN;
    CHECK_EQ_STR(test, world_items(&everything), "2 items, 0 certain\nL2: none\nL1: none\n");
    rules_world_book()->lines[1].line.booked_day = INT32_MAX - 2;
    CHECK_EQ_STR(test, world_items(&everything),
                 "2 items, 2 certain\nL2: certain R1 own transfer = line 1 | lines 2,1;\nL1: certain R1 own transfer = line 2 | lines 2,1;\n");
}

static void t_a_card_night_at_the_first_day_saturates(ctest_t *test) {
    rules_world_reset();
    CHECK_EQ_U64(test, rules_world_account("wallet", BOOKS_ACCOUNT_ACQUIRER_WALLET, WORLD_EUR), 1);
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-08", 1200, WORLD_KIND_CARD_SETTLEMENT), 1);
    rules_world_book()->lines[0].line.booked_day = INT32_MIN;
    CHECK(test, strstr(world_item(1, BOOKS_FROM_BANK), "certain R4 card settlement") != NULL);
}

static bool request_line(void) {
    rules_world_reset();
    if (rules_world_account("bank-a", BOOKS_ACCOUNT_BANK, WORLD_EUR) != 1) return false;
    if (rules_world_line(1, "2026-11-20", -2500, WORLD_KIND_TRANSFER_OUT) != 1) return false;
    if (!world_line_texts(1, "Crew", "Advance", supplier_iban)) return false;
    return world_request(2500, supplier_iban, "2026-11-10") == 1;
}

static void t_a_stored_request_out_of_shape_is_not_offered(ctest_t *test) {
    static const char certain[] = "L1: certain R5 payment request by IBAN = request 1 | lines 1;\n";
    CHECK(test, request_line());
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), certain);
    world_bank()->request[0].iban_len = UINT8_MAX;
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, request_line());
    world_bank()->request[0].requested_utc = INT64_MAX;
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    world_bank()->request[0].requested_utc = INT64_MIN;
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    rules_world_book()->lines[0].line.booked_day = INT32_MIN;
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    world_bank()->request[0].requested_utc = 0;
    rules_world_book()->lines[0].line.booked_day = INT32_MAX;
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static bool huge_invoices(uint8_t kind) {
    world_use_draft(true);
    if (rules_world_invoice(1000, kind, "H-1", supplier_iban) != 1 || rules_world_invoice(1000, kind, "H-2", supplier_iban) != 2) {
        return false;
    }
    if (!world_draft_member(BOOKS_MEMBER_INVOICE, 1, 1000 - INT64_MAX)) return false;
    return world_draft_member(BOOKS_MEMBER_INVOICE, 2, 1000 - INT64_MAX);
}

static void t_invoice_sums_past_the_limit_are_refused(ctest_t *test) {
    rules_world_reset();
    CHECK_EQ_U64(test, rules_world_cash("2026-11-20", -3000, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES), 1);
    CHECK(test, huge_invoices(INVOICES_KIND_INVOICE));
    CHECK(test, world_link_cash(1, 1) && world_link_cash(2, 1));
    CHECK_EQ_I64(test, rules_open(world_inputs(), BOOKS_MEMBER_INVOICE, 1), INT64_MAX);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_CASH), "C1: none\n");
    CHECK(test, one_line(-2, WORLD_KIND_TRANSFER_OUT));
    CHECK(test, world_line_texts(1, "Supplier", "Goods", supplier_iban));
    CHECK(test, huge_invoices(INVOICES_KIND_INVOICE));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_a_plan_past_the_limit_is_refused(ctest_t *test) {
    static rules_plan plan;
    int64_t sum = 0;
    rules_world_reset();
    CHECK(test, huge_invoices(INVOICES_KIND_INVOICE));
    rules_plan_clear(&plan);
    CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_INVOICE, 1));
    CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_INVOICE, 2));
    CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_REASON, 0));
    CHECK(test, !rules_explained_sum(world_inputs(), &plan, &sum));
    CHECK(test, !rules_allocation(world_inputs(), &plan, 2, &sum));
    world_draft()->member[0].amount_cents = 1000 + INT64_MAX / 2 + 1;
    world_draft()->member[1].amount_cents = 1000 + INT64_MAX / 2;
    CHECK(test, rules_explained_sum(world_inputs(), &plan, &sum));
    CHECK_EQ_I64(test, sum, 0);
    CHECK(test, rules_allocation(world_inputs(), &plan, 2, &sum));
    CHECK_EQ_I64(test, sum, INT64_MAX);
    world_draft()->member[1].amount_cents++;
    CHECK(test, !rules_allocation(world_inputs(), &plan, 2, &sum));
}

static void t_a_plan_count_past_its_array_is_cut(ctest_t *test) {
    static rules_plan plan;
    int64_t sum = 0;
    CHECK(test, one_line(-30, WORLD_KIND_FEE));
    rules_plan_clear(&plan);
    CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_LINE, 1));
    plan.count = UINT32_MAX;
    CHECK(test, rules_money_sum(world_inputs(), &plan, &sum));
    CHECK_EQ_I64(test, sum, -30);
    CHECK(test, !rules_allocation(world_inputs(), &plan, RULES_PLAN_MAX, &sum));
    CHECK(test, !rules_plan_add(&plan, BOOKS_MEMBER_LINE, 1));
}

CTEST_SUITE("rules_stored",
            {"an_allocation_past_the_limit_leaves_nothing_open", t_an_allocation_past_the_limit_leaves_nothing_open},
            {"draft_sums_past_the_limit_leave_nothing_open", t_draft_sums_past_the_limit_leave_nothing_open},
            {"counts_past_their_arrays_are_cut", t_counts_past_their_arrays_are_cut},
            {"extreme_days_neither_wrap_nor_match", t_extreme_days_neither_wrap_nor_match},
            {"a_card_night_at_the_first_day_saturates", t_a_card_night_at_the_first_day_saturates},
            {"a_stored_request_out_of_shape_is_not_offered", t_a_stored_request_out_of_shape_is_not_offered},
            {"invoice_sums_past_the_limit_are_refused", t_invoice_sums_past_the_limit_are_refused},
            {"a_plan_past_the_limit_is_refused", t_a_plan_past_the_limit_is_refused},
            {"a_plan_count_past_its_array_is_cut", t_a_plan_count_past_its_array_is_cut})
