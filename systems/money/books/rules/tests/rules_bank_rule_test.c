#include "ctest/ctest.h"
#include "systems/money/books/rules/tests/rules_world.h"

static bool accounts(void) {
    rules_world_reset();
    if (rules_world_account("bank-a", BOOKS_ACCOUNT_BANK, WORLD_EUR) != 1) return false;
    if (rules_world_account("wallet", BOOKS_ACCOUNT_ACQUIRER_WALLET, WORLD_EUR) != 2) return false;
    return rules_world_account("bank-b", BOOKS_ACCOUNT_BANK, WORLD_EUR) == 3;
}

static bool transfer_pair(const char *second_day, uint8_t second_account) {
    if (!accounts()) return false;
    if (rules_world_line(1, "2026-11-04", 500, WORLD_KIND_OWN_TRANSFER) != 1) return false;
    return rules_world_line(second_account, second_day, -500, WORLD_KIND_OWN_TRANSFER) == 2;
}

static void t_own_transfer_finds_the_other_side_within_three_days(ctest_t *test) {
    CHECK(test, transfer_pair("2026-11-07", 3));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R1 own transfer = line 2 | lines 1,2;\n");
    CHECK_EQ_STR(test, world_item(2, BOOKS_FROM_BANK), "L2: certain R1 own transfer = line 1 | lines 1,2;\n");
    CHECK(test, transfer_pair("2026-11-01", 3));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R1 own transfer = line 2 | lines 2,1;\n");
}

static void t_own_transfer_ignores_four_days_and_the_same_account(ctest_t *test) {
    CHECK(test, transfer_pair("2026-11-08", 3));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, transfer_pair("2026-10-31", 3));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, transfer_pair("2026-11-05", 1));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_own_transfer_ignores_a_voided_or_matched_side(ctest_t *test) {
    CHECK(test, transfer_pair("2026-11-05", 3));
    CHECK(test, rules_world_void_line(2));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, transfer_pair("2026-11-05", 3));
    CHECK_EQ_U64(test, rules_world_add(0, BOOKS_MEMBER_LINE, 2, -500), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, world_add_reason(1, BOOKS_REASON_FEE, 500), WORLD_ACCEPTED);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_own_transfer_needs_the_opposite_amount(ctest_t *test) {
    CHECK(test, accounts());
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-04", 500, WORLD_KIND_OWN_TRANSFER), 1);
    CHECK_EQ_U64(test, rules_world_line(3, "2026-11-05", 500, WORLD_KIND_OWN_TRANSFER), 2);
    CHECK_EQ_U64(test, rules_world_line(3, "2026-11-05", -499, WORLD_KIND_OWN_TRANSFER), 3);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_two_sides_make_every_candidate_a_maybe(ctest_t *test) {
    CHECK(test, transfer_pair("2026-11-05", 3));
    CHECK_EQ_U64(test, rules_world_line(3, "2026-11-06", -500, WORLD_KIND_TRANSFER_OUT), 3);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK),
                 "L1: maybe R1 own transfer = line 2 | lines 1,2; maybe R1 own transfer = line 3 | lines 1,3;\n");
    CHECK_EQ_STR(test, world_item(2, BOOKS_FROM_BANK), "L2: maybe R1 own transfer = line 1 | lines 1,2;\n");
}

static void t_a_late_transfer_without_a_side_is_in_transit(ctest_t *test) {
    CHECK(test, accounts());
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-27", -700, WORLD_KIND_PAYOUT), 1);
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-28", -700, WORLD_KIND_PAYOUT), 2);
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-30", 700, WORLD_KIND_CASH_DEPOSIT), 3);
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-30", -800, WORLD_KIND_TRANSFER_OUT), 4);
    CHECK_EQ_U64(test, rules_world_line(1, "2026-12-29", -900, WORLD_KIND_OWN_TRANSFER), 5);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK_EQ_STR(test, world_item(2, BOOKS_FROM_BANK), "L2: maybe R1 in transit = reason own_transfer | lines 2;\n");
    CHECK_EQ_STR(test, world_item(3, BOOKS_FROM_BANK), "L3: maybe R1 in transit = reason own_transfer | lines 3;\n");
    CHECK_EQ_STR(test, world_item(4, BOOKS_FROM_BANK), "L4: none\n");
    CHECK_EQ_STR(test, world_item(5, BOOKS_FROM_BANK), "L5: maybe R1 in transit = reason own_transfer | lines 5;\n");
}

static bool deposit(const char *night, uint8_t kind) {
    if (!accounts() || rules_world_line(1, "2026-11-12", 300, WORLD_KIND_CASH_DEPOSIT) != 1) return false;
    return rules_world_cash(night, -300, kind, LEDGER_SHARED_CATEGORY_PASS_THROUGH) == 1;
}

static void t_cash_movement_finds_a_transfer_within_three_days(ctest_t *test) {
    CHECK(test, deposit("2026-11-09", LEDGER_SHARED_KIND_TRANSFER));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R2 cash deposit = cash 1 | lines 1 | cash 1;\n");
    CHECK(test, deposit("2026-11-15", LEDGER_SHARED_KIND_TRANSFER));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R2 cash deposit = cash 1 | lines 1 | cash 1;\n");
    CHECK(test, deposit("2026-11-08", LEDGER_SHARED_KIND_TRANSFER));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, deposit("2026-11-16", LEDGER_SHARED_KIND_TRANSFER));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_cash_movement_needs_an_open_transfer_entry(ctest_t *test) {
    CHECK(test, deposit("2026-11-11", LEDGER_SHARED_KIND_EXPENSE));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, deposit("2026-11-11", LEDGER_SHARED_KIND_TRANSFER));
    CHECK(test, rules_world_void_cash(1));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, deposit("2026-11-11", LEDGER_SHARED_KIND_TRANSFER));
    CHECK_EQ_U64(test, rules_world_cash("2026-11-11", 300, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_PASS_THROUGH), 2);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R2 cash deposit = cash 1 | lines 1 | cash 1;\n");
}

static void t_a_withdrawal_names_its_direction(ctest_t *test) {
    uint8_t transfer = LEDGER_SHARED_KIND_TRANSFER, through = LEDGER_SHARED_CATEGORY_PASS_THROUGH;
    CHECK(test, accounts());
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-15", -400, WORLD_KIND_CASH_WITHDRAWAL), 1);
    CHECK_EQ_U64(test, rules_world_cash("2026-11-14", 400, transfer, through), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R2 cash withdrawal = cash 1 | lines 1 | cash 1;\n");
    CHECK_EQ_U64(test, rules_world_cash("2026-11-16", 400, transfer, through), 2);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK),
                 "L1: maybe R2 cash withdrawal = cash 1 | lines 1 | cash 1; maybe R2 cash withdrawal = cash 2 | lines 1 | cash 2;\n");
}

static bool fee_line(int64_t cents, uint8_t kind, const char *reference) {
    if (!accounts() || rules_world_line(1, "2026-11-16", cents, kind) != 1) return false;
    return world_line_texts(1, "Example Bank", reference, NULL);
}

static void t_a_fee_kind_line_is_a_certain_fee(ctest_t *test) {
    CHECK(test, fee_line(-30, WORLD_KIND_FEE, "Transfer"));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R3 fee row = reason fee | lines 1;\n");
    CHECK(test, fee_line(-90000, WORLD_KIND_FEE, NULL));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R3 fee row = reason fee | lines 1;\n");
    CHECK(test, fee_line(30, WORLD_KIND_FEE, "Fee"));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_a_small_line_naming_a_fee_is_a_maybe_fee(ctest_t *test) {
    CHECK(test, fee_line(-500, WORLD_KIND_TRANSFER_OUT, "Monthly FEE"));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: maybe R3 fee row = reason fee | lines 1;\n");
    CHECK(test, fee_line(-501, WORLD_KIND_TRANSFER_OUT, "Monthly FEE"));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, fee_line(200, WORLD_KIND_TRANSFER_IN, "Fee refund"));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, fee_line(-200, WORLD_KIND_TRANSFER_OUT, "Monthly charge"));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_fee_words_fold_latin_and_cyrillic_case(ctest_t *test) {
    static const char *const references[] = {
        "service fee", "\xD0\xA2\xD0\x90\xD0\x9A\xD0\xA1\xD0\x90", "\xD0\xA2\xD0\xB0\xD0\xBA\xD1\x81\xD0\xB0 7",
        "\xD0\x9A\xD0\x9E\xD0\x9C\xD0\x98\xD0\xA1\xD0\x98\xD0\x9E\xD0\x9D",
        "\xD0\xB1\xD0\xB0\xD0\xBD\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0 \xD0\xBA\xD0\xBE\xD0\xBC\xD0\xB8\xD1\x81\xD0\xB8\xD0\xBE\xD0\xBD"};
    for (uint32_t place = 0; place < sizeof references / sizeof references[0]; place++) {
        CHECK(test, fee_line(-120, WORLD_KIND_TRANSFER_OUT, references[place]));
        CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: maybe R3 fee row = reason fee | lines 1;\n");
    }
    CHECK(test, fee_line(-120, WORLD_KIND_TRANSFER_OUT, "\xD0\xA2\xD0\x90\xD0\x9A"));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_a_wallet_settlement_is_card_income_of_the_night(ctest_t *test) {
    CHECK(test, accounts());
    CHECK_EQ_U64(test, rules_world_line(2, "2026-11-08", 1200, WORLD_KIND_CARD_SETTLEMENT), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK),
                 "L1: certain R4 card settlement = reason card_income night 2026-11-07 | lines 1;\n");
    CHECK(test, world_card_night(1, "2026-11-03", 4));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK),
                 "L1: certain R4 card settlement = reason card_income night 2026-11-03 | lines 1;\n");
    rules_world_book()->lines[0].line.value_day = 0;
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK),
                 "L1: certain R4 card settlement = reason card_income night 2026-11-07 | lines 1;\n");
}

static void t_card_settlement_needs_a_wallet_and_money_in(ctest_t *test) {
    CHECK(test, accounts());
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-08", 1200, WORLD_KIND_CARD_SETTLEMENT), 1);
    CHECK_EQ_U64(test, rules_world_line(2, "2026-11-18", -1200, WORLD_KIND_CARD_SETTLEMENT), 2);
    CHECK_EQ_U64(test, rules_world_line(2, "2026-11-28", 1200, WORLD_KIND_TRANSFER_IN), 3);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK_EQ_STR(test, world_item(2, BOOKS_FROM_BANK), "L2: none\n");
    CHECK_EQ_STR(test, world_item(3, BOOKS_FROM_BANK), "L3: none\n");
}

CTEST_SUITE("rules_bank_rule",
            {"own_transfer_finds_the_other_side_within_three_days", t_own_transfer_finds_the_other_side_within_three_days},
            {"own_transfer_ignores_four_days_and_the_same_account", t_own_transfer_ignores_four_days_and_the_same_account},
            {"own_transfer_ignores_a_voided_or_matched_side", t_own_transfer_ignores_a_voided_or_matched_side},
            {"own_transfer_needs_the_opposite_amount", t_own_transfer_needs_the_opposite_amount},
            {"two_sides_make_every_candidate_a_maybe", t_two_sides_make_every_candidate_a_maybe},
            {"a_late_transfer_without_a_side_is_in_transit", t_a_late_transfer_without_a_side_is_in_transit},
            {"cash_movement_finds_a_transfer_within_three_days", t_cash_movement_finds_a_transfer_within_three_days},
            {"cash_movement_needs_an_open_transfer_entry", t_cash_movement_needs_an_open_transfer_entry},
            {"a_withdrawal_names_its_direction", t_a_withdrawal_names_its_direction},
            {"a_fee_kind_line_is_a_certain_fee", t_a_fee_kind_line_is_a_certain_fee},
            {"a_small_line_naming_a_fee_is_a_maybe_fee", t_a_small_line_naming_a_fee_is_a_maybe_fee},
            {"fee_words_fold_latin_and_cyrillic_case", t_fee_words_fold_latin_and_cyrillic_case},
            {"a_wallet_settlement_is_card_income_of_the_night", t_a_wallet_settlement_is_card_income_of_the_night},
            {"card_settlement_needs_a_wallet_and_money_in", t_card_settlement_needs_a_wallet_and_money_in})
