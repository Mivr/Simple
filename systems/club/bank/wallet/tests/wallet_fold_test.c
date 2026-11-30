#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/tests/wlfx.h"

static wallet_slice_t g_slice;
static wallet_slice_t g_once;

static void fold(uint16_t type, const void *payload, size_t bytes) {
    ev_t fact = wlfx_ev(type, payload, bytes);
    wallet_fold(&g_slice, &fact);
}

static bool twice_is_once(uint16_t type, const void *payload, size_t bytes) {
    fold(type, payload, bytes);
    memcpy(&g_once, &g_slice, sizeof g_once);
    fold(type, payload, bytes);
    return memcmp(&g_once, &g_slice, sizeof g_once) == 0;
}

static void t_balance_set_inserts_replaces_and_twice_is_once(ctest_t *t) {
    wallet_balance_t balance = wlfx_balance(WLFX_WALLET_BGN, 300, WLFX_BGN, 0);
    wallet_balance_t lower = wlfx_balance(WLFX_WALLET_EUR, 100, WLFX_EUR, 1);
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(t, twice_is_once(WALLET_BALANCE_SET, &balance, sizeof balance));
    fold(WALLET_BALANCE_SET, &lower, sizeof lower);
    CHECK_EQ_U64(t, g_slice.n_wallets, 2);
    CHECK_EQ_U64(t, g_slice.wallets[0].wallet, WLFX_WALLET_EUR);
    balance.amount_cents = 1;
    fold(WALLET_BALANCE_SET, &balance, sizeof balance);
    CHECK_EQ_I64(t, g_slice.wallets[1].amount_cents, 1);
    CHECK_EQ_U64(t, g_slice.n_rejected, 0);
}

static void t_beneficiary_set_keeps_ids_ascending_and_twice_is_once(ctest_t *t) {
    wallet_beneficiary_t high = wlfx_beneficiary(40, 0, wlfx_iban(2));
    wallet_beneficiary_t low = wlfx_beneficiary(3, 0, wlfx_iban(3));
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(t, twice_is_once(WALLET_BENEFICIARY_SET, &high, sizeof high));
    CHECK(t, twice_is_once(WALLET_BENEFICIARY_SET, &low, sizeof low));
    CHECK_EQ_U64(t, g_slice.n_payees, 2);
    CHECK_EQ_U64(t, g_slice.payees[0].account[1], 3);
    CHECK_EQ_U64(t, g_slice.payees[1].account[1], 40);
    high.flags = WALLET_BENEFICIARY_GONE | WALLET_BENEFICIARY_ARCHIVED;
    CHECK(t, twice_is_once(WALLET_BENEFICIARY_SET, &high, sizeof high));
    CHECK_EQ_U64(t, g_slice.payees[1].flags, WALLET_BENEFICIARY_GONE | WALLET_BENEFICIARY_ARCHIVED);
}

static void t_beneficiary_named_sets_one_text_and_twice_is_once(ctest_t *t) {
    wallet_beneficiary_t beneficiary = wlfx_beneficiary(5, 0, wlfx_iban(5));
    wallet_name_t name = wlfx_name(5, WALLET_NAME_FRIENDLY, "Sound rental");
    memset(&g_slice, 0, sizeof g_slice);
    fold(WALLET_BENEFICIARY_SET, &beneficiary, sizeof beneficiary);
    name.flags = WALLET_NAME_FLAG_CUT;
    CHECK(t, twice_is_once(WALLET_BENEFICIARY_NAMED, &name, sizeof name));
    CHECK_EQ_U64(t, g_slice.payees[0].friendly_len, 12);
    CHECK_EQ_U64(t, g_slice.payees[0].name_len, 0);
    CHECK_EQ_U64(t, g_slice.payees[0].flags, WALLET_BENEFICIARY_FRIENDLY_CUT);
}

static void t_txn_set_takes_the_next_slot_and_twice_is_once(ctest_t *t) {
    wallet_txn_t txn = wlfx_txn(1, WLFX_TIME, 990);
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(t, twice_is_once(WALLET_TXN_SET, &txn, sizeof txn));
    CHECK_EQ_U64(t, g_slice.n_txns, 1);
    CHECK_EQ_U64(t, g_slice.txn_next, 1);
    CHECK_EQ_I64(t, g_slice.newest_txn_utc, WLFX_TIME);
}

static void t_rejected_counts_only(ctest_t *t) {
    wallet_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = WALLET_PUT_TXN;
    rejected.reason = WALLET_REJECT_BAD_TIME;
    memset(&g_slice, 0, sizeof g_slice);
    fold(WALLET_REJECTED, &rejected, sizeof rejected);
    fold(WALLET_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(t, g_slice.n_rejected, 2);
    CHECK_EQ_U64(t, g_slice.n_wallets + g_slice.n_payees + g_slice.n_txns, 0);
}

static bool only_counted(unsigned rejected) {
    memset(&g_once, 0, sizeof g_once);
    g_once.n_rejected = rejected;
    return memcmp(&g_slice, &g_once, sizeof g_once) == 0;
}

static void t_a_malformed_balance_name_or_txn_counts_as_rejected_only(ctest_t *t) {
    wallet_balance_t balance = wlfx_balance(0, 1, WLFX_EUR, 0);
    wallet_name_t unknown = wlfx_name(4, WALLET_NAME_BENEFICIARY, "Nobody");
    wallet_txn_t txn = wlfx_txn(1, 0, 1);
    memset(&g_slice, 0, sizeof g_slice);
    fold(WALLET_BALANCE_SET, &balance, sizeof balance);
    fold(WALLET_BENEFICIARY_NAMED, &unknown, sizeof unknown);
    fold(WALLET_TXN_SET, &txn, sizeof txn);
    CHECK_EQ_U64(t, g_slice.n_rejected, 3);
    CHECK(t, only_counted(3));
}

static void t_a_malformed_beneficiary_counts_as_rejected_only(ctest_t *t) {
    wallet_beneficiary_t marker = wlfx_end(0);
    wallet_beneficiary_t cut_flag = wlfx_beneficiary(1, 0, wlfx_iban(1));
    wallet_beneficiary_t bad_iban = wlfx_beneficiary(1, 0, "BG96EXMP12341012345678");
    cut_flag.flags = WALLET_BENEFICIARY_NAME_CUT;
    memset(&g_slice, 0, sizeof g_slice);
    fold(WALLET_BENEFICIARY_SET, &marker, sizeof marker);
    fold(WALLET_BENEFICIARY_SET, &cut_flag, sizeof cut_flag);
    fold(WALLET_BENEFICIARY_SET, &bad_iban, sizeof bad_iban);
    CHECK_EQ_U64(t, g_slice.n_rejected, 3);
    CHECK(t, only_counted(3));
}

static void t_a_fact_of_another_version_counts_and_other_types_do_nothing(ctest_t *t) {
    wallet_balance_t balance = wlfx_balance(WLFX_WALLET_EUR, 1, WLFX_EUR, 0);
    ev_t fact = wlfx_ev(WALLET_BALANCE_SET, &balance, sizeof balance);
    ev_t command = wlfx_ev(WALLET_PUT_BALANCE, &balance, sizeof balance);
    memset(&g_slice, 0, sizeof g_slice);
    fact.h.ver = WALLET_TYPE_VERSION + 1;
    wallet_fold(&g_slice, &fact);
    CHECK_EQ_U64(t, g_slice.n_rejected, 1);
    CHECK_EQ_U64(t, g_slice.n_wallets, 0);
    wallet_fold(&g_slice, &command);
    wallet_fold(NULL, &command);
    wallet_fold(&g_slice, NULL);
    CHECK_EQ_U64(t, g_slice.n_rejected, 1);
    CHECK_EQ_U64(t, g_slice.n_wallets, 0);
}

static void t_the_rejected_counter_saturates(ctest_t *t) {
    wallet_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    memset(&g_slice, 0, sizeof g_slice);
    g_slice.n_rejected = UINT32_MAX;
    fold(WALLET_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(t, g_slice.n_rejected, UINT32_MAX);
}

CTEST_SUITE("wallet_fold",
    {"balance_set_inserts_replaces_and_twice_is_once", t_balance_set_inserts_replaces_and_twice_is_once},
    {"beneficiary_set_keeps_ids_ascending_and_twice_is_once", t_beneficiary_set_keeps_ids_ascending_and_twice_is_once},
    {"beneficiary_named_sets_one_text_and_twice_is_once", t_beneficiary_named_sets_one_text_and_twice_is_once},
    {"txn_set_takes_the_next_slot_and_twice_is_once", t_txn_set_takes_the_next_slot_and_twice_is_once},
    {"rejected_counts_only", t_rejected_counts_only},
    {"a_malformed_balance_name_or_txn_counts_as_rejected_only",
     t_a_malformed_balance_name_or_txn_counts_as_rejected_only},
    {"a_malformed_beneficiary_counts_as_rejected_only", t_a_malformed_beneficiary_counts_as_rejected_only},
    {"a_fact_of_another_version_counts_and_other_types_do_nothing",
     t_a_fact_of_another_version_counts_and_other_types_do_nothing},
    {"the_rejected_counter_saturates", t_the_rejected_counter_saturates})
