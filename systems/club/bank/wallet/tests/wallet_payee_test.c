#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/tests/wlfx.h"

static wlfx_run_t g_run;
static wallet_slice_t g_replayed;
static const unsigned k_three[] = {1, 2, 3};

static uint8_t refused_with(wallet_beneficiary_t beneficiary) {
    wlfx_reset(&g_run);
    if (wlfx_put_beneficiary(&g_run, &beneficiary) != 1 || wlfx_fact_type(&g_run, 0) != WALLET_REJECTED) return 0;
    return wlfx_reason(&g_run);
}

static wallet_beneficiary_t first(void) { return wlfx_beneficiary(1, 0, wlfx_iban(1)); }

static bool gone(unsigned number) {
    const wallet_payee_t *payee = wlfx_payee(&g_run, number);
    return payee != NULL && (payee->flags & WALLET_BENEFICIARY_GONE) != 0;
}

static void t_unknown_flags_a_currency_above_999_or_reserved_is_bad_field(ctest_t *t) {
    wallet_beneficiary_t beneficiary = first();
    beneficiary.flags = WALLET_BENEFICIARY_GONE;
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_FIELD);
    beneficiary.flags = WALLET_BENEFICIARY_NAME_CUT;
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_FIELD);
    beneficiary = first();
    beneficiary.currency = 1000;
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_FIELD);
    beneficiary = first();
    beneficiary.reserved[1] = 9;
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_FIELD);
}

static void t_a_bad_length_tail_or_check_number_is_bad_iban(ctest_t *t) {
    wallet_beneficiary_t beneficiary = wlfx_beneficiary(1, 0, "NO63XMPL001234");
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_IBAN);
    beneficiary = wlfx_beneficiary(1, 0, "LC65QQQQ00000000000000000000000000");
    beneficiary.iban_len = 35;
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_IBAN);
    beneficiary = first();
    beneficiary.iban[30] = 'X';
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_IBAN);
    beneficiary = wlfx_beneficiary(1, 0, "BG96EXMP12341012345678");
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_IBAN);
    beneficiary.flags = 4;
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_FIELD);
}

static void t_a_rejection_carries_the_account_as_received(ctest_t *t) {
    wallet_beneficiary_t beneficiary = wlfx_beneficiary(7, 0, "BG96EXMP12341012345678");
    wallet_rejected_t rejected;
    CHECK_EQ_U64(t, refused_with(beneficiary), WALLET_REJECT_BAD_IBAN);
    rejected = wlfx_rejected(&g_run);
    CHECK_EQ_MEM(t, rejected.record, sizeof rejected.record, beneficiary.account, sizeof beneficiary.account);
    CHECK_EQ_U64(t, rejected.command, WALLET_PUT_BENEFICIARY);
}

static void t_an_end_marker_with_reserved_bytes_is_bad_field(ctest_t *t) {
    wallet_beneficiary_t marker = wlfx_end(0);
    marker.reserved[0] = 1;
    CHECK_EQ_U64(t, refused_with(marker), WALLET_REJECT_BAD_FIELD);
}

static void t_a_first_list_sets_each_beneficiary_with_a_zero_previous(ctest_t *t) {
    wallet_beneficiary_t second = wlfx_beneficiary(2, 1, wlfx_iban(2));
    wallet_beneficiary_t given = first();
    wallet_beneficiary_t fact;
    static const uint8_t zero[CLUB_ID_BYTES] = {0};
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &given), 1);
    fact = wlfx_fact_beneficiary(&g_run, 0);
    CHECK_EQ_MEM(t, &fact, sizeof fact, &given, sizeof given);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &second), 1);
    fact = wlfx_fact_beneficiary(&g_run, 0);
    CHECK_EQ_MEM(t, fact.prev_account, sizeof fact.prev_account, zero, sizeof zero);
    CHECK_EQ_MEM(t, fact.account, sizeof fact.account, second.account, sizeof second.account);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 1);
    CHECK_EQ_U64(t, g_run.slice.n_payees, 3);
    CHECK(t, wlfx_is(wallet_payee_iban(wlfx_payee(&g_run, 3)), wlfx_iban(3)));
    CHECK_EQ_U64(t, wlfx_payee(&g_run, 2)->currency, WLFX_EUR);
}

static void t_the_same_list_again_gives_no_facts(ctest_t *t) {
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 3);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 0);
    CHECK_EQ_U64(t, g_run.n_log, 3);
}

static void t_one_removed_in_the_middle_is_marked_gone_with_its_stored_values(ctest_t *t) {
    static const unsigned without_two[] = {1, 3};
    wallet_beneficiary_t fact;
    wallet_beneficiary_t put = wlfx_beneficiary(3, 1, wlfx_iban(3));
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 3);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &put), 1);
    fact = wlfx_fact_beneficiary(&g_run, 0);
    CHECK_EQ_U64(t, fact.account[1], 2);
    CHECK_EQ_U64(t, fact.flags, WALLET_BENEFICIARY_GONE);
    CHECK(t, wlfx_is((core_str_t){fact.iban, fact.iban_len}, wlfx_iban(2)));
    CHECK(t, gone(2));
    CHECK(t, !gone(1) && !gone(3));
    CHECK_EQ_U64(t, wlfx_pull(&g_run, without_two, 2), 0);
}

static void t_one_removed_at_the_end_is_found_by_the_end_marker(ctest_t *t) {
    static const unsigned first_two[] = {1, 2};
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 3);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, first_two, 2), 1);
    CHECK_EQ_U64(t, wlfx_fact_beneficiary(&g_run, 0).account[1], 3);
    CHECK(t, gone(3));
    CHECK(t, !gone(2));
}

static void t_an_empty_list_marks_every_beneficiary_gone(ctest_t *t) {
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 3);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, NULL, 0), 3);
    CHECK(t, gone(1) && gone(2) && gone(3));
    CHECK_EQ_U64(t, g_run.slice.n_payees, 3);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, NULL, 0), 0);
}

static void t_eight_removed_at_once_take_seven_then_one_on_the_next_pull(ctest_t *t) {
    static const unsigned nine[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    static const unsigned last_only[] = {9};
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, nine, 9), 9);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, last_only, 1), 7);
    CHECK(t, gone(7) && !gone(8));
    CHECK_EQ_U64(t, wlfx_pull(&g_run, last_only, 1), 1);
    CHECK(t, gone(8) && !gone(9));
    CHECK_EQ_U64(t, wlfx_pull(&g_run, last_only, 1), 0);
}

static void t_a_removed_one_returning_is_set_again_without_gone(ctest_t *t) {
    static const unsigned without_two[] = {1, 3};
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 3);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, without_two, 2), 1);
    CHECK(t, gone(2));
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 1);
    CHECK_EQ_U64(t, wlfx_fact_beneficiary(&g_run, 0).flags, 0);
    CHECK(t, !gone(2));
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

static void t_archiving_and_unarchiving_set_the_beneficiary(ctest_t *t) {
    wallet_beneficiary_t beneficiary = wlfx_beneficiary(2, 1, wlfx_iban(2));
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 3);
    beneficiary.flags = WALLET_BENEFICIARY_ARCHIVED;
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &beneficiary), 1);
    CHECK_EQ_U64(t, wlfx_payee(&g_run, 2)->flags, WALLET_BENEFICIARY_ARCHIVED);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &beneficiary), 0);
    beneficiary.flags = 0;
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &beneficiary), 1);
    CHECK_EQ_U64(t, wlfx_payee(&g_run, 2)->flags, 0);
}

static void t_a_changed_iban_or_currency_sets_it_again_and_keeps_its_names(ctest_t *t) {
    wallet_beneficiary_t beneficiary = wlfx_beneficiary(2, 1, wlfx_iban(5));
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 3);
    CHECK_EQ_U64(t, wlfx_put_name(&g_run, 2, WALLET_NAME_BENEFICIARY, "Example Ice Ltd"), 1);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &beneficiary), 1);
    CHECK(t, wlfx_is(wallet_payee_iban(wlfx_payee(&g_run, 2)), wlfx_iban(5)));
    beneficiary.currency = WLFX_BGN;
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &beneficiary), 1);
    CHECK_EQ_U64(t, wlfx_payee(&g_run, 2)->currency, WLFX_BGN);
    CHECK(t, wlfx_is(wallet_payee_name(wlfx_payee(&g_run, 2)), "Example Ice Ltd"));
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

static void t_a_put_out_of_order_marks_nothing(ctest_t *t) {
    wallet_beneficiary_t backwards = wlfx_beneficiary(1, 3, wlfx_iban(1));
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 3);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &backwards), 0);
    CHECK(t, !gone(1) && !gone(2) && !gone(3));
}

static void t_a_put_naming_itself_as_previous_marks_nothing(ctest_t *t) {
    wallet_beneficiary_t unknown_previous = wlfx_beneficiary(3, 3, wlfx_iban(3));
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_pull(&g_run, k_three, 3), 3);
    CHECK_EQ_U64(t, wlfx_put_beneficiary(&g_run, &unknown_previous), 0);
    CHECK(t, !gone(1) && !gone(2) && !gone(3));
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
