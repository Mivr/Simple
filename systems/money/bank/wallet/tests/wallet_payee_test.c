#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"
#include "systems/money/bank/wallet/tests/wallet_direct.h"

static const unsigned three[] = {1, 2, 3};

static uint8_t refused_with(bank_wallet_beneficiary beneficiary) {
    if (bench_put_beneficiary(&beneficiary) != 1 || wallet_bench_kind(0) != BANK_WALLET_REJECTED) return 0;
    return wallet_bench_reason();
}

static bank_wallet_beneficiary first(void) {
    return bench_beneficiary(1, 0, bench_iban(1));
}

static bool gone(unsigned number) {
    const wallet_payee *payee = bench_payee(number);
    return payee != NULL && (payee->flags & BANK_BENEFICIARY_GONE) != 0;
}

static bool direct_refused(const bank_wallet_beneficiary *beneficiary, uint8_t reason) {
    direct_call call = {.kind = BANK_WALLET_PUT_BENEFICIARY, .payload = beneficiary, .payload_bytes = sizeof *beneficiary,
                        .book = wallet_bench_book()};
    return direct_only_rejected(wallet_direct_run(&call), BANK_WALLET_COMMAND_PUT_BENEFICIARY, reason);
}

static void t_unknown_flags_a_currency_above_999_or_reserved_is_bad_field(ctest_t *test) {
    bank_wallet_beneficiary beneficiary = first();
    CHECK(test, wallet_bench_open());
    beneficiary.flags = BANK_BENEFICIARY_GONE;
    CHECK_EQ_U64(test, refused_with(beneficiary), BANK_WALLET_REJECT_BAD_FIELD);
    beneficiary.flags = BANK_BENEFICIARY_NAME_CUT;
    CHECK_EQ_U64(test, refused_with(beneficiary), BANK_WALLET_REJECT_BAD_FIELD);
    beneficiary = first();
    beneficiary.currency = 1000;
    CHECK_EQ_U64(test, refused_with(beneficiary), BANK_WALLET_REJECT_BAD_FIELD);
    beneficiary = first();
    beneficiary.reserved[1] = 9;
    CHECK(test, direct_refused(&beneficiary, BANK_WALLET_REJECT_BAD_FIELD));
}

static void t_a_bad_length_tail_or_check_number_is_bad_iban(ctest_t *test) {
    bank_wallet_beneficiary beneficiary = bench_beneficiary(1, 0, "NO63XMPL001234");
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, refused_with(beneficiary), BANK_WALLET_REJECT_BAD_IBAN);
    beneficiary = bench_beneficiary(1, 0, "LC65QQQQ00000000000000000000000000");
    beneficiary.iban_len = 35;
    CHECK_EQ_U64(test, refused_with(beneficiary), BANK_WALLET_REJECT_BAD_IBAN);
    beneficiary = first();
    beneficiary.iban[30] = 'X';
    CHECK_EQ_U64(test, refused_with(beneficiary), BANK_WALLET_REJECT_BAD_IBAN);
    beneficiary = bench_beneficiary(1, 0, "BG96EXMP12341012345678");
    CHECK_EQ_U64(test, refused_with(beneficiary), BANK_WALLET_REJECT_BAD_IBAN);
    beneficiary.flags = 4;
    CHECK_EQ_U64(test, refused_with(beneficiary), BANK_WALLET_REJECT_BAD_FIELD);
}

static void t_a_rejection_carries_the_account_as_received(ctest_t *test) {
    bank_wallet_beneficiary beneficiary = bench_beneficiary(7, 0, "BG96EXMP12341012345678");
    bank_wallet_rejected rejected;
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, refused_with(beneficiary), BANK_WALLET_REJECT_BAD_IBAN);
    rejected = wallet_bench_rejected();
    CHECK_EQ_MEM(test, rejected.record, sizeof rejected.record, beneficiary.account, sizeof beneficiary.account);
    CHECK_EQ_U64(test, rejected.command, BANK_WALLET_COMMAND_PUT_BENEFICIARY);
}

static void t_an_end_marker_with_reserved_bytes_is_bad_field(ctest_t *test) {
    bank_wallet_beneficiary marker = wallet_bench_end(0);
    CHECK(test, wallet_bench_open());
    marker.reserved[0] = 1;
    CHECK(test, direct_refused(&marker, BANK_WALLET_REJECT_BAD_FIELD));
    CHECK_EQ_I64(test, wallet_bench_send(BANK_WALLET_PUT_BENEFICIARY, &marker, sizeof marker), EVTEST_INVALID);
}

static void t_a_first_list_sets_each_beneficiary_with_a_zero_previous(ctest_t *test) {
    bank_wallet_beneficiary second = bench_beneficiary(2, 1, bench_iban(2));
    bank_wallet_beneficiary given = first();
    bank_wallet_beneficiary fact;
    static const uint8_t zero[BANK_ID_BYTES] = {0};
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_beneficiary(&given), 1);
    fact = bench_fact_beneficiary(0);
    CHECK_EQ_MEM(test, &fact, sizeof fact, &given, sizeof given);
    CHECK_EQ_U64(test, bench_put_beneficiary(&second), 1);
    fact = bench_fact_beneficiary(0);
    CHECK_EQ_MEM(test, fact.prev_account, sizeof fact.prev_account, zero, sizeof zero);
    CHECK_EQ_MEM(test, fact.account, sizeof fact.account, second.account, sizeof second.account);
    CHECK_EQ_U64(test, bench_pull(three, 3), 1);
    CHECK_EQ_U64(test, wallet_bench_book()->n_payees, 3);
    CHECK(test, wallet_bench_is(wallet_payee_iban(bench_payee(3)), bench_iban(3)));
    CHECK_EQ_U64(test, bench_payee(2)->currency, BENCH_EUR);
}

static void t_the_same_list_again_gives_no_facts(ctest_t *test) {
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(three, 3), 3);
    CHECK_EQ_U64(test, bench_pull(three, 3), 0);
    CHECK(test, bench_refold_same());
}

static void t_one_removed_in_the_middle_is_marked_gone_with_its_stored_values(ctest_t *test) {
    static const unsigned without_two[] = {1, 3};
    bank_wallet_beneficiary fact;
    bank_wallet_beneficiary put = bench_beneficiary(3, 1, bench_iban(3));
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(three, 3), 3);
    CHECK_EQ_U64(test, bench_put_beneficiary(&put), 1);
    fact = bench_fact_beneficiary(0);
    CHECK_EQ_U64(test, fact.account[1], 2);
    CHECK_EQ_U64(test, fact.flags, BANK_BENEFICIARY_GONE);
    CHECK(test, wallet_bench_is((core_str_t){fact.iban, fact.iban_len}, bench_iban(2)));
    CHECK(test, gone(2));
    CHECK(test, !gone(1) && !gone(3));
    CHECK_EQ_U64(test, bench_pull(without_two, 2), 0);
}

static void t_one_removed_at_the_end_is_found_by_the_end_marker(ctest_t *test) {
    static const unsigned first_two[] = {1, 2};
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(three, 3), 3);
    CHECK_EQ_U64(test, bench_pull(first_two, 2), 1);
    CHECK_EQ_U64(test, bench_fact_beneficiary(0).account[1], 3);
    CHECK(test, gone(3));
    CHECK(test, !gone(2));
}

static void t_an_empty_list_marks_every_beneficiary_gone(ctest_t *test) {
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(three, 3), 3);
    CHECK_EQ_U64(test, bench_pull(NULL, 0), 3);
    CHECK(test, gone(1) && gone(2) && gone(3));
    CHECK_EQ_U64(test, wallet_bench_book()->n_payees, 3);
    CHECK_EQ_U64(test, bench_pull(NULL, 0), 0);
}

static void t_eight_removed_at_once_take_seven_then_one_on_the_next_pull(ctest_t *test) {
    static const unsigned nine[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    static const unsigned last_only[] = {9};
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(nine, 9), 9);
    CHECK_EQ_U64(test, bench_pull(last_only, 1), 7);
    CHECK(test, gone(7) && !gone(8));
    CHECK_EQ_U64(test, bench_pull(last_only, 1), 1);
    CHECK(test, gone(8) && !gone(9));
    CHECK_EQ_U64(test, bench_pull(last_only, 1), 0);
}

static void t_a_removed_one_returning_is_set_again_without_gone(ctest_t *test) {
    static const unsigned without_two[] = {1, 3};
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(three, 3), 3);
    CHECK_EQ_U64(test, bench_pull(without_two, 2), 1);
    CHECK(test, gone(2));
    CHECK_EQ_U64(test, bench_pull(three, 3), 1);
    CHECK_EQ_U64(test, bench_fact_beneficiary(0).flags, 0);
    CHECK(test, !gone(2));
    CHECK(test, bench_refold_same());
}

static void t_archiving_and_unarchiving_set_the_beneficiary(ctest_t *test) {
    bank_wallet_beneficiary beneficiary = bench_beneficiary(2, 1, bench_iban(2));
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(three, 3), 3);
    beneficiary.flags = BANK_BENEFICIARY_ARCHIVED;
    CHECK_EQ_U64(test, bench_put_beneficiary(&beneficiary), 1);
    CHECK_EQ_U64(test, bench_payee(2)->flags, BANK_BENEFICIARY_ARCHIVED);
    CHECK_EQ_U64(test, bench_put_beneficiary(&beneficiary), 0);
    beneficiary.flags = 0;
    CHECK_EQ_U64(test, bench_put_beneficiary(&beneficiary), 1);
    CHECK_EQ_U64(test, bench_payee(2)->flags, 0);
}

static void t_a_changed_iban_or_currency_sets_it_again_and_keeps_its_names(ctest_t *test) {
    bank_wallet_beneficiary beneficiary = bench_beneficiary(2, 1, bench_iban(5));
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(three, 3), 3);
    CHECK_EQ_U64(test, bench_put_name(2, BANK_NAME_BENEFICIARY, "Example Ice Ltd"), 1);
    CHECK_EQ_U64(test, bench_put_beneficiary(&beneficiary), 1);
    CHECK(test, wallet_bench_is(wallet_payee_iban(bench_payee(2)), bench_iban(5)));
    beneficiary.currency = BENCH_BGN;
    CHECK_EQ_U64(test, bench_put_beneficiary(&beneficiary), 1);
    CHECK_EQ_U64(test, bench_payee(2)->currency, BENCH_BGN);
    CHECK(test, wallet_bench_is(wallet_payee_name(bench_payee(2)), "Example Ice Ltd"));
    CHECK(test, bench_refold_same());
}

static void t_a_put_out_of_order_marks_nothing(ctest_t *test) {
    bank_wallet_beneficiary backwards = bench_beneficiary(1, 3, bench_iban(1));
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(three, 3), 3);
    CHECK_EQ_U64(test, bench_put_beneficiary(&backwards), 0);
    CHECK(test, !gone(1) && !gone(2) && !gone(3));
}

static void t_a_put_naming_itself_as_previous_marks_nothing(ctest_t *test) {
    bank_wallet_beneficiary unknown_previous = bench_beneficiary(3, 3, bench_iban(3));
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_pull(three, 3), 3);
    CHECK_EQ_U64(test, bench_put_beneficiary(&unknown_previous), 0);
    CHECK(test, !gone(1) && !gone(2) && !gone(3));
}

CTEST_SUITE("wallet_payee",
    {"unknown_flags_a_currency_above_999_or_reserved_is_bad_field",
     t_unknown_flags_a_currency_above_999_or_reserved_is_bad_field},
    {"a_bad_length_tail_or_check_number_is_bad_iban", t_a_bad_length_tail_or_check_number_is_bad_iban},
    {"a_rejection_carries_the_account_as_received", t_a_rejection_carries_the_account_as_received},
    {"an_end_marker_with_reserved_bytes_is_bad_field", t_an_end_marker_with_reserved_bytes_is_bad_field},
    {"a_first_list_sets_each_beneficiary_with_a_zero_previous",
     t_a_first_list_sets_each_beneficiary_with_a_zero_previous},
    {"the_same_list_again_gives_no_facts", t_the_same_list_again_gives_no_facts},
    {"one_removed_in_the_middle_is_marked_gone_with_its_stored_values",
     t_one_removed_in_the_middle_is_marked_gone_with_its_stored_values},
    {"one_removed_at_the_end_is_found_by_the_end_marker", t_one_removed_at_the_end_is_found_by_the_end_marker},
    {"an_empty_list_marks_every_beneficiary_gone", t_an_empty_list_marks_every_beneficiary_gone},
    {"eight_removed_at_once_take_seven_then_one_on_the_next_pull",
     t_eight_removed_at_once_take_seven_then_one_on_the_next_pull},
    {"a_removed_one_returning_is_set_again_without_gone", t_a_removed_one_returning_is_set_again_without_gone},
    {"archiving_and_unarchiving_set_the_beneficiary", t_archiving_and_unarchiving_set_the_beneficiary},
    {"a_changed_iban_or_currency_sets_it_again_and_keeps_its_names",
     t_a_changed_iban_or_currency_sets_it_again_and_keeps_its_names},
    {"a_put_out_of_order_marks_nothing", t_a_put_out_of_order_marks_nothing},
    {"a_put_naming_itself_as_previous_marks_nothing", t_a_put_naming_itself_as_previous_marks_nothing})
