#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/tests/wlfx.h"

static wlfx_run_t g_run;
static wallet_slice_t g_replayed;
static ev_t g_emitted[WALLET_MAX_EMIT];

static uint8_t refused_with(wallet_balance_t balance) {
    wlfx_reset(&g_run);
    if (wlfx_put_balance(&g_run, &balance) != 1 || wlfx_fact_type(&g_run, 0) != WALLET_REJECTED) return 0;
    return wlfx_reason(&g_run);
}

static wallet_balance_t eur(void) { return wlfx_balance(WLFX_WALLET_EUR, 125075, WLFX_EUR, 1); }

static void t_a_bad_wallet_currency_primary_or_reserved_is_bad_field(ctest_t *t) {
    wallet_balance_t balance = eur();
    balance.wallet = 0;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_FIELD);
    balance = eur();
    balance.currency = 0;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_FIELD);
    balance.currency = 1000;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_FIELD);
    balance = eur();
    balance.primary = 2;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_FIELD);
    balance = eur();
    balance.reserved[4] = 1;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_FIELD);
}

static void t_an_amount_beyond_the_limit_is_bad_amount(ctest_t *t) {
    wallet_balance_t balance = eur();
    balance.amount_cents = (int64_t)WALLET_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_AMOUNT);
    balance = eur();
    balance.available_cents = -(int64_t)WALLET_BALANCE_MAX_CENTS - 1;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_AMOUNT);
    balance = eur();
    balance.overdraft_cents = (int64_t)WALLET_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_AMOUNT);
}

static void t_amounts_at_the_limit_are_accepted(ctest_t *t) {
    wallet_balance_t balance = eur();
    balance.amount_cents = WALLET_BALANCE_MAX_CENTS;
    balance.available_cents = -(int64_t)WALLET_BALANCE_MAX_CENTS;
    balance.overdraft_cents = WALLET_BALANCE_MAX_CENTS;
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 1);
    CHECK_EQ_U64(t, wlfx_fact_type(&g_run, 0), WALLET_BALANCE_SET);
}

static void t_a_time_not_after_the_epoch_is_bad_time(ctest_t *t) {
    wallet_balance_t balance = eur();
    balance.changed_utc = 0;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_TIME);
    balance.changed_utc = -5;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_TIME);
}

static void t_checks_run_in_contract_order(ctest_t *t) {
    wallet_balance_t balance = eur();
    balance.changed_utc = 0;
    balance.amount_cents = (int64_t)WALLET_BALANCE_MAX_CENTS + 1;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_AMOUNT);
    balance.primary = 3;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_FIELD);
}

static void t_a_rejection_names_the_command_and_a_zero_record(ctest_t *t) {
    wallet_balance_t balance = eur();
    wallet_rejected_t rejected;
    static const uint8_t zero[CLUB_ID_BYTES] = {0};
    balance.wallet = 0;
    CHECK_EQ_U64(t, refused_with(balance), WALLET_REJECT_BAD_FIELD);
    rejected = wlfx_rejected(&g_run);
    CHECK_EQ_U64(t, rejected.command, WALLET_PUT_BALANCE);
    CHECK_EQ_MEM(t, rejected.record, sizeof rejected.record, zero, sizeof zero);
    CHECK_EQ_U64(t, g_run.slice.n_rejected, 1);
    CHECK_EQ_U64(t, g_run.slice.n_wallets, 0);
}

static void t_a_new_balance_is_set_with_corr_and_time_of_its_command(ctest_t *t) {
    wallet_balance_t balance = eur();
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 1);
    CHECK_EQ_U64(t, g_run.facts[0].h.type, WALLET_BALANCE_SET);
    CHECK_EQ_U64(t, g_run.facts[0].h.corr, WLFX_CORR);
    CHECK_EQ_U64(t, g_run.facts[0].h.mono_ms, WLFX_MONO_MS);
    CHECK_EQ_MEM(t, g_run.facts[0].p.b, sizeof balance, &balance, sizeof balance);
    CHECK_EQ_U64(t, g_run.slice.n_wallets, 1);
    CHECK_EQ_I64(t, g_run.slice.wallets[0].amount_cents, 125075);
}

static void t_an_unchanged_balance_with_a_newer_time_gives_nothing(ctest_t *t) {
    wallet_balance_t balance = eur();
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 1);
    balance.changed_utc += 3600;
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 0);
    CHECK_EQ_I64(t, g_run.slice.wallets[0].changed_utc, WLFX_TIME);
}

static void t_each_changed_value_sets_the_balance_again(ctest_t *t) {
    wallet_balance_t balance = eur();
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 1);
    balance.amount_cents = 99;
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 1);
    balance.available_cents = 98;
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 1);
    balance.overdraft_cents = 5000;
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 1);
    balance.currency = WLFX_BGN;
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 1);
    balance.primary = 0;
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &balance), 1);
    CHECK_EQ_U64(t, g_run.slice.n_wallets, 1);
    CHECK_EQ_MEM(t, &g_run.slice.wallets[0], sizeof balance, &balance, sizeof balance);
    CHECK(t, wlfx_replay_same(&g_run, &g_replayed));
}

static void t_wallets_are_kept_ascending_by_id(ctest_t *t) {
    wallet_balance_t high = wlfx_balance(900, 1, WLFX_EUR, 0);
    wallet_balance_t low = wlfx_balance(100, 2, WLFX_EUR, 0);
    wallet_balance_t middle = wlfx_balance(500, 3, WLFX_BGN, 1);
    const wallet_balance_t *listed[4];
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &high) + wlfx_put_balance(&g_run, &low), 2);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &middle), 1);
    CHECK_EQ_U64(t, wallet_balances(&g_run.slice, listed, 4), 3);
    CHECK_EQ_U64(t, listed[0]->wallet, 100);
    CHECK_EQ_U64(t, listed[1]->wallet, 500);
    CHECK_EQ_U64(t, listed[2]->wallet, 900);
    CHECK_EQ_U64(t, wallet_balances(&g_run.slice, listed, 2), 2);
    CHECK_EQ_U64(t, wallet_balances(&g_run.slice, listed, 0), 0);
    CHECK_EQ_U64(t, wallet_balances(NULL, listed, 4), 0);
    CHECK_EQ_U64(t, wallet_balances(&g_run.slice, NULL, 4), 0);
}

static void t_primary_prefers_the_flagged_wallet_then_the_lowest(ctest_t *t) {
    wallet_balance_t low = wlfx_balance(100, 1, WLFX_EUR, 0);
    wallet_balance_t flagged = wlfx_balance(700, 2, WLFX_EUR, 1);
    wallet_balance_t other = wlfx_balance(300, 3, WLFX_BGN, 0);
    wallet_balance_t other_high = wlfx_balance(800, 4, WLFX_BGN, 0);
    wlfx_reset(&g_run);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &low) + wlfx_put_balance(&g_run, &flagged), 2);
    CHECK_EQ_U64(t, wlfx_put_balance(&g_run, &other_high) + wlfx_put_balance(&g_run, &other), 2);
    CHECK_EQ_U64(t, wallet_primary(&g_run.slice, WLFX_EUR)->wallet, 700);
    CHECK_EQ_U64(t, wallet_primary(&g_run.slice, WLFX_BGN)->wallet, 300);
    CHECK(t, wallet_primary(&g_run.slice, 840) == NULL);
    CHECK(t, wallet_primary(NULL, WLFX_EUR) == NULL);
}

static void t_a_wrong_version_a_fact_or_null_arguments_produce_nothing(ctest_t *t) {
    wallet_balance_t balance = eur();
    ev_t command = wlfx_ev(WALLET_PUT_BALANCE, &balance, sizeof balance);
    ev_t fact = wlfx_ev(WALLET_BALANCE_SET, &balance, sizeof balance);
    const void *slices[1] = {&g_run.slice};
    rx_emit_t out = {g_emitted, 0, WALLET_MAX_EMIT};
    wlfx_reset(&g_run);
    command.h.ver = WALLET_TYPE_VERSION + 1;
    CHECK_EQ_U64(t, wlfx_submit_event(&g_run, &command), 0);
    CHECK_EQ_U64(t, wlfx_submit_event(&g_run, &fact), 0);
    command.h.ver = WALLET_TYPE_VERSION;
    wallet_react(NULL, &command, &out);
    wallet_react(slices, NULL, &out);
    wallet_react(slices, &command, NULL);
    CHECK_EQ_U64(t, out.n, 0);
    CHECK_EQ_U64(t, g_run.n_log, 0);
}

CTEST_SUITE("wallet_balance",
    {"a_bad_wallet_currency_primary_or_reserved_is_bad_field",
     t_a_bad_wallet_currency_primary_or_reserved_is_bad_field},
    {"an_amount_beyond_the_limit_is_bad_amount", t_an_amount_beyond_the_limit_is_bad_amount},
    {"amounts_at_the_limit_are_accepted", t_amounts_at_the_limit_are_accepted},
    {"a_time_not_after_the_epoch_is_bad_time", t_a_time_not_after_the_epoch_is_bad_time},
    {"checks_run_in_contract_order", t_checks_run_in_contract_order},
    {"a_rejection_names_the_command_and_a_zero_record", t_a_rejection_names_the_command_and_a_zero_record},
    {"a_new_balance_is_set_with_corr_and_time_of_its_command",
     t_a_new_balance_is_set_with_corr_and_time_of_its_command},
    {"an_unchanged_balance_with_a_newer_time_gives_nothing", t_an_unchanged_balance_with_a_newer_time_gives_nothing},
    {"each_changed_value_sets_the_balance_again", t_each_changed_value_sets_the_balance_again},
    {"wallets_are_kept_ascending_by_id", t_wallets_are_kept_ascending_by_id},
    {"primary_prefers_the_flagged_wallet_then_the_lowest", t_primary_prefers_the_flagged_wallet_then_the_lowest},
    {"a_wrong_version_a_fact_or_null_arguments_produce_nothing",
     t_a_wrong_version_a_fact_or_null_arguments_produce_nothing})
