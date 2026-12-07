#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/rules/tests/rules_world.h"

static rules_plan plan;

static bool fee_world(int64_t cents) {
    rules_world_reset();
    if (rules_world_account("bank-a", BOOKS_ACCOUNT_BANK, WORLD_EUR) != 1) return false;
    return rules_world_line(1, "2026-11-16", cents, WORLD_KIND_FEE) == 1;
}

static void line_and_reason(uint8_t reason) {
    rules_plan_clear(&plan);
    plan.reason = reason;
    (void)rules_plan_add(&plan, BOOKS_MEMBER_LINE, 1);
    (void)rules_plan_add(&plan, BOOKS_MEMBER_REASON, 0);
}

static int64_t allocation_of(uint32_t member) {
    int64_t cents = INT64_MAX;
    if (!rules_allocation(world_inputs(), &plan, member, &cents)) return INT64_MIN;
    return cents;
}

static void give(uint32_t member, int64_t cents) {
    plan.members[member].amount_given = 1;
    plan.members[member].amount_cents = cents;
}

static void t_the_reason_takes_the_rest_of_the_money(ctest_t *test) {
    int64_t money = 0, explained = 0;
    CHECK(test, fee_world(-30));
    CHECK_EQ_STR(test, world_plan(1, BOOKS_FROM_BANK), "line 1 -30, reason 30");
    line_and_reason(BOOKS_REASON_FEE);
    CHECK(test, rules_money_sum(world_inputs(), &plan, &money));
    CHECK(test, rules_explained_sum(world_inputs(), &plan, &explained));
    CHECK_EQ_I64(test, money, -30);
    CHECK_EQ_I64(test, explained, 30);
}

static void t_a_given_amount_takes_the_sign_of_its_member(ctest_t *test) {
    CHECK(test, fee_world(-30));
    line_and_reason(BOOKS_REASON_FEE);
    give(0, 20);
    CHECK_EQ_I64(test, allocation_of(0), -20);
    CHECK_EQ_I64(test, allocation_of(1), 20);
    CHECK(test, fee_world(30));
    line_and_reason(BOOKS_REASON_OTHER_TAX);
    give(0, 20);
    CHECK_EQ_I64(test, allocation_of(0), 20);
    CHECK_EQ_I64(test, allocation_of(1), -20);
}

static void t_a_given_amount_outside_its_range_is_not_given(ctest_t *test) {
    int64_t cents = 0;
    CHECK(test, fee_world(-30));
    line_and_reason(BOOKS_REASON_FEE);
    give(0, -5);
    CHECK(test, !rules_given(&plan, 0, &cents));
    CHECK_EQ_I64(test, allocation_of(0), -30);
    give(0, BOOKS_AMOUNT_MAX_CENTS + 1);
    CHECK_EQ_I64(test, allocation_of(0), -30);
    give(0, BOOKS_AMOUNT_MAX_CENTS);
    CHECK(test, rules_given(&plan, 0, &cents));
    CHECK_EQ_I64(test, cents, BOOKS_AMOUNT_MAX_CENTS);
    plan.members[0].amount_given = 0;
    CHECK(test, !rules_given(&plan, 0, &cents));
    CHECK(test, !rules_given(&plan, 2, &cents));
    CHECK_EQ_I64(test, allocation_of(2), INT64_MIN);
}

static void t_a_given_reason_takes_the_sign_of_its_reason(ctest_t *test) {
    CHECK(test, fee_world(-30));
    line_and_reason(BOOKS_REASON_FEE);
    give(1, 10);
    CHECK_EQ_I64(test, allocation_of(1), 10);
    line_and_reason(BOOKS_REASON_CARD_INCOME);
    give(1, 10);
    CHECK_EQ_I64(test, allocation_of(1), -10);
    line_and_reason(BOOKS_REASON_OWN_TRANSFER);
    give(1, 10);
    CHECK_EQ_I64(test, allocation_of(1), 10);
    CHECK(test, fee_world(30));
    line_and_reason(BOOKS_REASON_OWN_TRANSFER);
    give(1, 10);
    CHECK_EQ_I64(test, allocation_of(1), -10);
}

static void t_invoices_and_cash_sign_a_given_amount_their_way(ctest_t *test) {
    rules_world_reset();
    CHECK_EQ_U64(test, rules_world_cash("2026-11-20", -3000, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES), 1);
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_CREDIT_NOTE, "CN-1", NULL), 1);
    CHECK_EQ_U64(test, world_request(700, "BG95EXMP12341012345678", "2026-11-10"), 1);
    rules_plan_clear(&plan);
    CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_CASH, 1));
    CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_INVOICE, 1));
    CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_REQUEST, 1));
    CHECK_EQ_I64(test, allocation_of(0), -3000);
    CHECK_EQ_I64(test, allocation_of(1), -1000);
    CHECK_EQ_I64(test, allocation_of(2), 700);
    give(0, 100);
    give(1, 200);
    give(2, 300);
    CHECK_EQ_I64(test, allocation_of(0), -100);
    CHECK_EQ_I64(test, allocation_of(1), -200);
    CHECK_EQ_I64(test, allocation_of(2), 300);
}

static void t_a_request_with_invoices_is_carried_by_its_invoices(ctest_t *test) {
    static const char iban[] = "BG95EXMP12341012345678";
    rules_world_reset();
    CHECK_EQ_U64(test, rules_world_account("bank-a", BOOKS_ACCOUNT_BANK, WORLD_EUR), 1);
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-18", -2500, WORLD_KIND_TRANSFER_OUT), 1);
    CHECK(test, world_line_texts(1, "Crew", "Advance", iban));
    CHECK_EQ_U64(test, world_request(2500, iban, "2026-11-10"), 1);
    CHECK_EQ_U64(test, rules_world_invoice(2500, INVOICES_KIND_INVOICE, "C-1", NULL), 1);
    CHECK(test, world_link_request(1, 1));
    CHECK_EQ_STR(test, world_plan(1, BOOKS_FROM_BANK), "line 1 -2500, invoice 1 2500, request 1 0");
    CHECK_EQ_U64(test, world_commit(1, BOOKS_FROM_BANK), 1);
    CHECK_EQ_I64(test, rules_open(world_inputs(), BOOKS_MEMBER_INVOICE, 1), 0);
}

static void t_an_unbalanced_plan_shows_its_difference(ctest_t *test) {
    int64_t money = 0, explained = 0;
    CHECK(test, fee_world(-1000));
    CHECK_EQ_U64(test, rules_world_invoice(400, INVOICES_KIND_INVOICE, "U-1", NULL), 1);
    rules_plan_clear(&plan);
    CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_LINE, 1));
    CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_INVOICE, 1));
    CHECK(test, rules_money_sum(world_inputs(), &plan, &money));
    CHECK(test, rules_explained_sum(world_inputs(), &plan, &explained));
    CHECK_EQ_I64(test, money, -1000);
    CHECK_EQ_I64(test, explained, 400);
}

static void t_the_draft_lowers_what_is_open(ctest_t *test) {
    CHECK(test, fee_world(-30));
    world_use_draft(true);
    CHECK(test, world_draft_member(BOOKS_MEMBER_LINE, 1, -10));
    CHECK_EQ_I64(test, rules_open(world_inputs(), BOOKS_MEMBER_LINE, 1), -20);
    CHECK_EQ_STR(test, world_plan(1, BOOKS_FROM_BANK), "line 1 -20, reason 20");
    CHECK(test, world_draft_member(BOOKS_MEMBER_LINE, 1, -20));
    CHECK_EQ_I64(test, rules_open(world_inputs(), BOOKS_MEMBER_LINE, 1), 0);
    CHECK_EQ_STR(test, world_plan(1, BOOKS_FROM_BANK), "no candidate");
    world_use_draft(false);
    CHECK_EQ_I64(test, rules_open(world_inputs(), BOOKS_MEMBER_LINE, 1), -30);
}

static void t_a_plan_holds_at_most_32_members(ctest_t *test) {
    rules_plan_clear(&plan);
    for (uint32_t member = 0; member < RULES_PLAN_MAX; member++) CHECK(test, rules_plan_add(&plan, BOOKS_MEMBER_LINE, member));
    CHECK(test, !rules_plan_add(&plan, BOOKS_MEMBER_LINE, 99));
    CHECK_EQ_U64(test, plan.count, 32);
    CHECK(test, !rules_plan_add(NULL, BOOKS_MEMBER_LINE, 1));
}

static void t_only_certain_applicable_candidates_are_applied(ctest_t *test) {
    rules_item item;
    memset(&item, 0, sizeof item);
    item.count = 2;
    item.candidates[0] = (rules_candidate){.rule = RULES_OWN_TRANSFER, .kind = BOOKS_MEMBER_REASON, .certain = 1, .transit = 1};
    item.candidates[1] = (rules_candidate){.rule = RULES_FEE_ROW, .kind = BOOKS_MEMBER_REASON, .certain = 1};
    CHECK(test, rules_to_apply(&item) == &item.candidates[1]);
    item.candidates[1].certain = 0;
    CHECK(test, rules_to_apply(&item) == NULL);
    item.candidates[0] = (rules_candidate){.rule = RULES_INVOICE_BY_IBAN, .kind = BOOKS_MEMBER_INVOICE, .certain = 1};
    CHECK(test, rules_to_apply(&item) == NULL);
    item.candidates[0] = (rules_candidate){.rule = RULES_CASH_ONLY, .reason = BOOKS_REASON_UNDOCUMENTED, .certain = 1};
    CHECK(test, rules_to_apply(&item) == NULL);
    item.candidates[0].reason = BOOKS_REASON_COUNT_DIFFERENCE;
    CHECK(test, rules_to_apply(&item) == &item.candidates[0]);
    item.count = RULES_CANDIDATES_MAX + 1u;
    CHECK(test, rules_to_apply(&item) == &item.candidates[0]);
}

CTEST_SUITE("rules_plan", {"the_reason_takes_the_rest_of_the_money", t_the_reason_takes_the_rest_of_the_money},
            {"a_given_amount_takes_the_sign_of_its_member", t_a_given_amount_takes_the_sign_of_its_member},
            {"a_given_amount_outside_its_range_is_not_given", t_a_given_amount_outside_its_range_is_not_given},
            {"a_given_reason_takes_the_sign_of_its_reason", t_a_given_reason_takes_the_sign_of_its_reason},
            {"invoices_and_cash_sign_a_given_amount_their_way", t_invoices_and_cash_sign_a_given_amount_their_way},
            {"a_request_with_invoices_is_carried_by_its_invoices", t_a_request_with_invoices_is_carried_by_its_invoices},
            {"an_unbalanced_plan_shows_its_difference", t_an_unbalanced_plan_shows_its_difference},
            {"the_draft_lowers_what_is_open", t_the_draft_lowers_what_is_open},
            {"a_plan_holds_at_most_32_members", t_a_plan_holds_at_most_32_members},
            {"only_certain_applicable_candidates_are_applied", t_only_certain_applicable_candidates_are_applied})
