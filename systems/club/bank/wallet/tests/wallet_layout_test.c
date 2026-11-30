#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/wallet.h"

static void t_payload_sizes_and_offsets_are_pinned(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(wallet_balance_t), 48);
    CHECK_EQ_U64(t, offsetof(wallet_balance_t, changed_utc), 32);
    CHECK_EQ_U64(t, offsetof(wallet_balance_t, currency), 40);
    CHECK_EQ_U64(t, offsetof(wallet_balance_t, primary), 42);
    CHECK_EQ_U64(t, sizeof(wallet_beneficiary_t), 72);
    CHECK_EQ_U64(t, offsetof(wallet_beneficiary_t, prev_account), 16);
    CHECK_EQ_U64(t, offsetof(wallet_beneficiary_t, iban), 32);
    CHECK_EQ_U64(t, offsetof(wallet_beneficiary_t, iban_len), 66);
    CHECK_EQ_U64(t, offsetof(wallet_beneficiary_t, flags), 67);
    CHECK_EQ_U64(t, offsetof(wallet_beneficiary_t, currency), 68);
    CHECK_EQ_U64(t, sizeof(wallet_name_t), 72);
    CHECK_EQ_U64(t, offsetof(wallet_name_t, field), 16);
    CHECK_EQ_U64(t, offsetof(wallet_name_t, text), 20);
    CHECK_EQ_U64(t, sizeof(wallet_txn_t), 72);
    CHECK_EQ_U64(t, offsetof(wallet_txn_t, created_utc), 16);
    CHECK_EQ_U64(t, offsetof(wallet_txn_t, wallet), 40);
    CHECK_EQ_U64(t, offsetof(wallet_txn_t, subtype), 48);
    CHECK_EQ_U64(t, offsetof(wallet_txn_t, text), 52);
    CHECK_EQ_U64(t, sizeof(wallet_rejected_t), 24);
    CHECK_EQ_U64(t, offsetof(wallet_rejected_t, command), 16);
    CHECK_EQ_U64(t, offsetof(wallet_rejected_t, reason), 18);
}

static void t_slice_parts_are_pinned(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(wallet_payee_t), 164);
    CHECK_EQ_U64(t, offsetof(wallet_payee_t, currency), 52);
    CHECK_EQ_U64(t, offsetof(wallet_payee_t, name), 56);
    CHECK_EQ_U64(t, offsetof(wallet_payee_t, friendly), 108);
    CHECK_EQ_U64(t, offsetof(wallet_payee_t, reserved), 160);
    CHECK_EQ_U64(t, offsetof(wallet_slice_t, payees), 384);
    CHECK_EQ_U64(t, offsetof(wallet_slice_t, txns), 21376);
    CHECK_EQ_U64(t, offsetof(wallet_slice_t, newest_txn_utc), 316288);
    CHECK_EQ_U64(t, offsetof(wallet_slice_t, n_rejected), 316312);
    CHECK_EQ_U64(t, sizeof(wallet_slice_t), 316320);
    CHECK_EQ_U64(t, WALLET_SLICE, CLUB_SLICE_BANK + 1);
}

static void t_type_ids_follow_the_bank_base(ctest_t *t) {
    CHECK_EQ_U64(t, WALLET_PUT_BALANCE, 0x0C08);
    CHECK_EQ_U64(t, WALLET_PUT_BENEFICIARY, 0x0C09);
    CHECK_EQ_U64(t, WALLET_PUT_BENEFICIARY_NAME, 0x0C0A);
    CHECK_EQ_U64(t, WALLET_PUT_TXN, 0x0C0B);
    CHECK_EQ_U64(t, WALLET_BALANCE_SET, 0x0C48);
    CHECK_EQ_U64(t, WALLET_BENEFICIARY_SET, 0x0C49);
    CHECK_EQ_U64(t, WALLET_BENEFICIARY_NAMED, 0x0C4A);
    CHECK_EQ_U64(t, WALLET_TXN_SET, 0x0C4B);
    CHECK_EQ_U64(t, WALLET_REJECTED, 0x0C4C);
}

static bool row_is(const ev_type_t *row, uint16_t id, uint8_t cls, size_t payload, const char *name) {
    return row->id == id && row->ver == WALLET_TYPE_VERSION && row->cls == cls && row->rank == 0 &&
           row->payload == payload && strcmp(row->name, name) == 0;
}

static void t_type_table_checks_with_commands_ephemeral_and_facts_durable(ctest_t *t) {
    CHECK(t, ev_table_check(wallet_types, wallet_n_types));
    CHECK_EQ_U64(t, wallet_n_types, 9);
    CHECK(t, row_is(&wallet_types[0], WALLET_PUT_BALANCE, EV_EPHEMERAL, 48, "wallet.put_balance"));
    CHECK(t, row_is(&wallet_types[1], WALLET_PUT_BENEFICIARY, EV_EPHEMERAL, 72, "wallet.put_beneficiary"));
    CHECK(t, row_is(&wallet_types[2], WALLET_PUT_BENEFICIARY_NAME, EV_EPHEMERAL, 72, "wallet.put_beneficiary_name"));
    CHECK(t, row_is(&wallet_types[3], WALLET_PUT_TXN, EV_EPHEMERAL, 72, "wallet.put_txn"));
    CHECK(t, row_is(&wallet_types[4], WALLET_BALANCE_SET, EV_DURABLE, 48, "wallet.balance_set"));
    CHECK(t, row_is(&wallet_types[5], WALLET_BENEFICIARY_SET, EV_DURABLE, 72, "wallet.beneficiary_set"));
    CHECK(t, row_is(&wallet_types[6], WALLET_BENEFICIARY_NAMED, EV_DURABLE, 72, "wallet.beneficiary_named"));
    CHECK(t, row_is(&wallet_types[7], WALLET_TXN_SET, EV_DURABLE, 72, "wallet.txn_set"));
    CHECK(t, row_is(&wallet_types[8], WALLET_REJECTED, EV_DURABLE, 24, "wallet.rejected"));
}

static void t_module_declares_one_fold_and_one_domain_reactor(ctest_t *t) {
    const club_fold_t *fold = &wallet_module.folds[0];
    const club_reactor_t *reactor = &wallet_module.reactors[0];
    CHECK_EQ_STR(t, wallet_module.name, "wallet");
    CHECK(t, wallet_module.types == wallet_types);
    CHECK_EQ_U64(t, wallet_module.n_types, 9);
    CHECK_EQ_U64(t, wallet_module.n_folds, 1);
    CHECK_EQ_U64(t, fold->slice, WALLET_SLICE);
    CHECK_EQ_U64(t, fold->bytes, sizeof(wallet_slice_t));
    CHECK(t, fold->fn == wallet_fold);
    CHECK_EQ_U64(t, fold->n_in, 5);
    CHECK_EQ_U64(t, wallet_module.n_reactors, 1);
    CHECK(t, reactor->fn == wallet_react);
    CHECK_EQ_U64(t, reactor->n_in, 4);
    CHECK_EQ_U64(t, reactor->n_reads, 1);
    CHECK_EQ_U64(t, reactor->reads[0], WALLET_SLICE);
    CHECK_EQ_U64(t, reactor->n_emits, 5);
    CHECK_EQ_U64(t, reactor->max_emit, WALLET_MAX_EMIT);
    CHECK_EQ_U64(t, reactor->rank, CLUB_RANK_DOMAIN);
}

CTEST_SUITE("wallet_layout",
    {"payload_sizes_and_offsets_are_pinned", t_payload_sizes_and_offsets_are_pinned},
    {"slice_parts_are_pinned", t_slice_parts_are_pinned},
    {"type_ids_follow_the_bank_base", t_type_ids_follow_the_bank_base},
    {"type_table_checks_with_commands_ephemeral_and_facts_durable",
     t_type_table_checks_with_commands_ephemeral_and_facts_durable},
    {"module_declares_one_fold_and_one_domain_reactor", t_module_declares_one_fold_and_one_domain_reactor})
