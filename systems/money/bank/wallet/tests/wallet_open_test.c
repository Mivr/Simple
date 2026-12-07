#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"
#include "systems/money/bank/wallet/tests/wallet_direct.h"

enum { INPUTS = 4, FOLDS = 5 };

static wallet_book before;

static void t_the_module_handles_the_four_inputs_and_folds_the_five_facts(ctest_t *test) {
    CHECK_EQ_U64(test, wallet_module.handler_count, INPUTS);
    CHECK_EQ_U64(test, wallet_module.read_count, 1);
    CHECK_EQ_U64(test, wallet_module.selector_count, 1);
    CHECK_EQ_U64(test, wallet_module.selectors[0].fold_count, FOLDS);
    CHECK_EQ_U64(test, wallet_module.state_bytes, WALLET_BOOK_BYTES);
    CHECK_EQ_STR(test, wallet_module.name, "bank.wallet");
    CHECK_EQ_STR(test, wallet_module.reads[0].selector, "bank.wallet");
    CHECK_EQ_STR(test, wallet_module.selectors[0].name, "bank.wallet");
}

static void t_the_state_is_the_old_slice_without_a_change_in_its_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(wallet_payee), 164);
    CHECK_EQ_U64(test, sizeof(wallet_book), 316320);
    CHECK_EQ_U64(test, offsetof(wallet_book, payees), 384);
    CHECK_EQ_U64(test, offsetof(wallet_book, txns), 21376);
    CHECK_EQ_U64(test, WALLET_WALLETS_CAP, 8);
    CHECK_EQ_U64(test, WALLET_PAYEES_CAP, 128);
    CHECK_EQ_U64(test, WALLET_TXNS_CAP, 4096);
}

static void t_every_handler_is_one_of_the_four_puts(ctest_t *test) {
    static const uint16_t puts[INPUTS] = {BANK_WALLET_PUT_BALANCE, BANK_WALLET_PUT_BENEFICIARY,
                                          BANK_WALLET_PUT_BENEFICIARY_NAME, BANK_WALLET_PUT_TXN};
    for (uint32_t index = 0; index < wallet_module.handler_count; index++) {
        CHECK_EQ_U64(test, wallet_module.handlers[index].kind, puts[index]);
    }
}

static void t_every_input_that_changes_something_emits_its_fact_in_the_step(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, 1, BENCH_EUR, 1);
    bank_wallet_beneficiary beneficiary = bench_beneficiary(1, 0, bench_iban(1));
    bank_wallet_txn txn = bench_txn(1, BENCH_TIME, 5);
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK(test, wallet_bench_only_kind(BANK_WALLET_BALANCE_SET));
    CHECK_EQ_U64(test, bench_put_beneficiary(&beneficiary), 1);
    CHECK(test, wallet_bench_only_kind(BANK_WALLET_BENEFICIARY_SET));
    CHECK_EQ_U64(test, bench_put_name(1, BANK_NAME_FRIENDLY, "Ice supplier"), 1);
    CHECK(test, wallet_bench_only_kind(BANK_WALLET_BENEFICIARY_NAMED));
    CHECK_EQ_U64(test, bench_put_txn(&txn), 1);
    CHECK(test, wallet_bench_only_kind(BANK_WALLET_TXN_SET));
}

static void t_every_refusable_input_is_refused_in_its_step(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(0, 1, BENCH_EUR, 0);
    bank_wallet_beneficiary beneficiary = bench_beneficiary(1, 0, "NO63XMPL001234");
    bank_wallet_txn txn = bench_txn(1, 0, 5);
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK(test, wallet_bench_only_rejected(BANK_WALLET_COMMAND_PUT_BALANCE, BANK_WALLET_REJECT_BAD_FIELD));
    CHECK_EQ_U64(test, bench_put_beneficiary(&beneficiary), 1);
    CHECK(test, wallet_bench_only_rejected(BANK_WALLET_COMMAND_PUT_BENEFICIARY, BANK_WALLET_REJECT_BAD_IBAN));
    CHECK_EQ_U64(test, bench_put_name(9, BANK_NAME_FRIENDLY, "Nobody"), 1);
    CHECK(test, wallet_bench_only_rejected(BANK_WALLET_COMMAND_PUT_BENEFICIARY_NAME, BANK_WALLET_REJECT_UNKNOWN));
    CHECK_EQ_U64(test, bench_put_txn(&txn), 1);
    CHECK(test, wallet_bench_only_rejected(BANK_WALLET_COMMAND_PUT_TXN, BANK_WALLET_REJECT_BAD_TIME));
    CHECK_EQ_U64(test, wallet_bench_book()->n_rejected, 4);
}

static void t_a_refused_step_leaves_the_book_as_it_was(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, 1, BENCH_EUR, 1);
    CHECK(test, wallet_bench_open());
    memcpy(&before, wallet_bench_book(), sizeof before);
    wallet_bench_refusing(true);
    CHECK_EQ_I64(test, wallet_bench_send(BANK_WALLET_PUT_BALANCE, &balance, sizeof balance), EVTEST_REFUSED);
    CHECK_EQ_U64(test, wallet_bench_outputs(), 1);
    CHECK_EQ_MEM(test, wallet_bench_book(), sizeof before, &before, sizeof before);
    wallet_bench_refusing(false);
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK(test, wallet_bench_only_kind(BANK_WALLET_BALANCE_SET));
    CHECK_EQ_U64(test, wallet_bench_book()->n_wallets, 1);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    static const unsigned pull[] = {1, 2, 3};
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, 1, BENCH_EUR, 1);
    bank_wallet_txn txn = bench_txn(1, BENCH_TIME, 5);
    CHECK(test, wallet_bench_open());
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK_EQ_U64(test, bench_pull(pull, 3), 3);
    CHECK_EQ_U64(test, bench_put_name(2, BANK_NAME_BENEFICIARY, "Example Ice Ltd"), 1);
    CHECK_EQ_U64(test, bench_put_txn(&txn), 1);
    CHECK_EQ_U64(test, bench_pull(pull, 1), 2);
    CHECK(test, bench_refold_same());
}

static void t_a_step_of_unknown_time_is_handled_as_any_other(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, 1, BENCH_EUR, 1);
    CHECK(test, wallet_bench_open());
    wallet_bench_set_time(INT64_MIN);
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    CHECK(test, wallet_bench_only_kind(BANK_WALLET_BALANCE_SET));
    CHECK_EQ_I64(test, wallet_bench_time(0), INT64_MIN);
    CHECK_EQ_U64(test, bench_put_balance(&balance), 0);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, 1, BENCH_EUR, 1);
    bank_wallet_balance changed = bench_balance(BENCH_WALLET_EUR, 2, BENCH_EUR, 1);
    CHECK(test, wallet_bench_open());
    wallet_bench_set_time(5000000);
    CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    wallet_bench_set_time(1000000);
    CHECK_EQ_U64(test, bench_put_balance(&changed), 1);
    CHECK_EQ_I64(test, wallet_bench_book()->wallets[0].amount_cents, 2);
}

static void t_a_call_without_the_book_emits_nothing(ctest_t *test) {
    static const unsigned char zeros[DIRECT_RECORD_BYTES] = {0};
    for (uint32_t index = 0; index < wallet_module.handler_count; index++) {
        direct_call call = {.kind = wallet_module.handlers[index].kind, .payload = zeros,
                            .payload_bytes = wallet_module.handlers[index].least};
        CHECK_EQ_U64(test, wallet_direct_run(&call)->reserves, 0);
    }
}

static void t_a_fact_kind_is_not_an_input(ctest_t *test) {
    static const unsigned char zeros[DIRECT_RECORD_BYTES] = {0};
    static const uint16_t facts[FOLDS] = {BANK_WALLET_BALANCE_SET, BANK_WALLET_BENEFICIARY_SET,
                                          BANK_WALLET_BENEFICIARY_NAMED, BANK_WALLET_TXN_SET, BANK_WALLET_REJECTED};
    CHECK(test, wallet_bench_open());
    for (uint32_t index = 0; index < FOLDS; index++) {
        direct_call call = {.kind = facts[index], .payload = zeros, .payload_bytes = sizeof zeros,
                            .book = wallet_bench_book()};
        CHECK_EQ_U64(test, wallet_direct_run(&call)->reserves, 0);
    }
}

CTEST_SUITE("wallet_open",
    {"the_module_handles_the_four_inputs_and_folds_the_five_facts",
     t_the_module_handles_the_four_inputs_and_folds_the_five_facts},
    {"the_state_is_the_old_slice_without_a_change_in_its_layout",
     t_the_state_is_the_old_slice_without_a_change_in_its_layout},
    {"every_handler_is_one_of_the_four_puts", t_every_handler_is_one_of_the_four_puts},
    {"every_input_that_changes_something_emits_its_fact_in_the_step",
     t_every_input_that_changes_something_emits_its_fact_in_the_step},
    {"every_refusable_input_is_refused_in_its_step", t_every_refusable_input_is_refused_in_its_step},
    {"a_refused_step_leaves_the_book_as_it_was", t_a_refused_step_leaves_the_book_as_it_was},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"a_step_of_unknown_time_is_handled_as_any_other", t_a_step_of_unknown_time_is_handled_as_any_other},
    {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
    {"a_call_without_the_book_emits_nothing", t_a_call_without_the_book_emits_nothing},
    {"a_fact_kind_is_not_an_input", t_a_fact_kind_is_not_an_input})
