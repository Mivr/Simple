#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"
#include "systems/money/bank/wallet/tests/wallet_direct.h"

static uint8_t refused_with(bank_wallet_balance balance) {
    if (bench_put_balance(&balance) != 1 || wallet_bench_kind(0) != BANK_WALLET_REJECTED) return 0;
    return wallet_bench_reason();
}

static bank_wallet_balance eur(void) {
    return bench_balance(BENCH_WALLET_EUR, 125075, BENCH_EUR, 1);
}

static bool direct_refused(const bank_wallet_balance *balance, uint8_t reason) {
    direct_call call = {.kind = BANK_WALLET_PUT_BALANCE, .payload = balance, .payload_bytes = sizeof *balance,
                        .book = wallet_bench_book()};
    return direct_only_rejected(wallet_direct_run(&call), BANK_WALLET_COMMAND_PUT_BALANCE, reason);
}

static void t_a_bad_wallet_currency_primary_or_reserved_is_bad_field(ctest_t *test) {
    bank_wallet_balance balance = eur();
    CHECK(test, wallet_bench_open());
    balance.wallet = 0;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_FIELD);
    balance = eur();
    balance.currency = 0;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_FIELD);
    balance.currency = 1000;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_FIELD);
    balance = eur();
    balance.primary = 2;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_FIELD);
    balance = eur();
    balance.reserved[4] = 1;
    CHECK(test, direct_refused(&balance, BANK_WALLET_REJECT_BAD_FIELD));
    CHECK_EQ_I64(test, wallet_bench_send(BANK_WALLET_PUT_BALANCE, &balance, sizeof balance), EVTEST_INVALID);
}

static void t_an_amount_beyond_the_limit_is_bad_amount(ctest_t *test) {
    bank_wallet_balance balance = eur();
    CHECK(test, wallet_bench_open());
    balance.amount_cents = (int64_t)BANK_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_AMOUNT);
    balance = eur();
    balance.available_cents = -(int64_t)BANK_BALANCE_MAX_CENTS - 1;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_AMOUNT);
    balance = eur();
    balance.overdraft_cents = (int64_t)BANK_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_AMOUNT);
}

static void t_amounts_at_the_limit_are_accepted(ctest_t *test) {
    bank_wallet_balance balance = eur();
    balance.amount_cents = BANK_BALANCE_MAX_CENTS;
    balance.available_cents = -(int64_t)BANK_BALANCE_MAX_CENTS;
    balance.overdraft_cents = BANK_BALANCE_MAX_CENTS;
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK_EQ_U64(test, wallet_bench_kind(0), BANK_WALLET_BALANCE_SET);
}

static void t_a_time_not_after_the_epoch_is_bad_time(ctest_t *test) {
    bank_wallet_balance balance = eur();
    CHECK(test, wallet_bench_open());
    balance.changed_utc = 0;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_TIME);
    balance.changed_utc = -5;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_TIME);
}

static void t_checks_run_in_contract_order(ctest_t *test) {
    bank_wallet_balance balance = eur();
    CHECK(test, wallet_bench_open());
    balance.changed_utc = 0;
    balance.amount_cents = (int64_t)BANK_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_AMOUNT);
    balance.primary = 3;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_FIELD);
}

static void t_a_rejection_names_the_command_and_a_zero_record(ctest_t *test) {
    bank_wallet_balance balance = eur();
    bank_wallet_rejected rejected;
    static const uint8_t zero[BANK_ID_BYTES] = {0};
    CHECK(test, wallet_bench_open());
    balance.wallet = 0;
    CHECK_EQ_U64(test, refused_with(balance), BANK_WALLET_REJECT_BAD_FIELD);
    rejected = wallet_bench_rejected();
    CHECK_EQ_U64(test, rejected.command, BANK_WALLET_COMMAND_PUT_BALANCE);
    CHECK_EQ_MEM(test, rejected.record, sizeof rejected.record, zero, sizeof zero);
    CHECK_EQ_U64(test, wallet_bench_book()->n_rejected, 1);
    CHECK_EQ_U64(test, wallet_bench_book()->n_wallets, 0);
}

static void t_a_new_balance_is_set_in_its_step(ctest_t *test) {
    bank_wallet_balance balance = eur();
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK_EQ_U64(test, wallet_bench_kind(0), BANK_WALLET_BALANCE_SET);
    CHECK_EQ_I64(test, wallet_bench_time(0), wallet_bench_step_time());
    CHECK_EQ_MEM(test, wallet_bench_payload(0), sizeof balance, &balance, sizeof balance);
    CHECK_EQ_U64(test, wallet_bench_book()->n_wallets, 1);
    CHECK_EQ_I64(test, wallet_bench_book()->wallets[0].amount_cents, 125075);
}

static void t_an_unchanged_balance_with_a_newer_time_gives_nothing(ctest_t *test) {
    bank_wallet_balance balance = eur();
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    balance.changed_utc += 3600;
    CHECK_EQ_U64(test, bench_put_balance(&balance), 0);
    CHECK_EQ_I64(test, wallet_bench_book()->wallets[0].changed_utc, BENCH_TIME);
}

static void t_each_changed_value_sets_the_balance_again(ctest_t *test) {
    bank_wallet_balance balance = eur();
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    balance.amount_cents = 99;
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    balance.available_cents = 98;
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    balance.overdraft_cents = 5000;
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    balance.currency = BENCH_BGN;
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    balance.primary = 0;
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK_EQ_U64(test, wallet_bench_book()->n_wallets, 1);
    CHECK_EQ_MEM(test, &wallet_bench_book()->wallets[0], sizeof balance, &balance, sizeof balance);
    CHECK(test, bench_refold_same());
}

static void t_wallets_are_kept_ascending_by_id(ctest_t *test) {
    bank_wallet_balance high = bench_balance(900, 1, BENCH_EUR, 0);
    bank_wallet_balance low = bench_balance(100, 2, BENCH_EUR, 0);
    bank_wallet_balance middle = bench_balance(500, 3, BENCH_BGN, 1);
    const bank_wallet_balance *listed[4];
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_balance(&high) + bench_put_balance(&low), 2);
    CHECK_EQ_U64(test, bench_put_balance(&middle), 1);
    CHECK_EQ_U64(test, wallet_balances(wallet_bench_book(), listed, 4), 3);
    CHECK_EQ_U64(test, listed[0]->wallet, 100);
    CHECK_EQ_U64(test, listed[1]->wallet, 500);
    CHECK_EQ_U64(test, listed[2]->wallet, 900);
    CHECK_EQ_U64(test, wallet_balances(wallet_bench_book(), listed, 2), 2);
    CHECK_EQ_U64(test, wallet_balances(wallet_bench_book(), listed, 0), 0);
    CHECK_EQ_U64(test, wallet_balances(NULL, listed, 4), 0);
    CHECK_EQ_U64(test, wallet_balances(wallet_bench_book(), NULL, 4), 0);
}

static void t_primary_prefers_the_flagged_wallet_then_the_lowest(ctest_t *test) {
    bank_wallet_balance low = bench_balance(100, 1, BENCH_EUR, 0);
    bank_wallet_balance flagged = bench_balance(700, 2, BENCH_EUR, 1);
    bank_wallet_balance other = bench_balance(300, 3, BENCH_BGN, 0);
    bank_wallet_balance other_high = bench_balance(800, 4, BENCH_BGN, 0);
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_balance(&low) + bench_put_balance(&flagged), 2);
    CHECK_EQ_U64(test, bench_put_balance(&other_high) + bench_put_balance(&other), 2);
    CHECK_EQ_U64(test, wallet_primary(wallet_bench_book(), BENCH_EUR)->wallet, 700);
    CHECK_EQ_U64(test, wallet_primary(wallet_bench_book(), BENCH_BGN)->wallet, 300);
    CHECK(test, wallet_primary(wallet_bench_book(), 840) == NULL);
    CHECK(test, wallet_primary(NULL, BENCH_EUR) == NULL);
}

CTEST_SUITE("wallet_balance",
    {"a_bad_wallet_currency_primary_or_reserved_is_bad_field",
     t_a_bad_wallet_currency_primary_or_reserved_is_bad_field},
    {"an_amount_beyond_the_limit_is_bad_amount", t_an_amount_beyond_the_limit_is_bad_amount},
    {"amounts_at_the_limit_are_accepted", t_amounts_at_the_limit_are_accepted},
    {"a_time_not_after_the_epoch_is_bad_time", t_a_time_not_after_the_epoch_is_bad_time},
    {"checks_run_in_contract_order", t_checks_run_in_contract_order},
    {"a_rejection_names_the_command_and_a_zero_record", t_a_rejection_names_the_command_and_a_zero_record},
    {"a_new_balance_is_set_in_its_step", t_a_new_balance_is_set_in_its_step},
    {"an_unchanged_balance_with_a_newer_time_gives_nothing", t_an_unchanged_balance_with_a_newer_time_gives_nothing},
    {"each_changed_value_sets_the_balance_again", t_each_changed_value_sets_the_balance_again},
    {"wallets_are_kept_ascending_by_id", t_wallets_are_kept_ascending_by_id},
    {"primary_prefers_the_flagged_wallet_then_the_lowest", t_primary_prefers_the_flagged_wallet_then_the_lowest})
