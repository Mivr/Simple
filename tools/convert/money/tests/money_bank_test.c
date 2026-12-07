#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "tools/convert/money/old/old_bank.h"
#include "tools/convert/money/tests/money_kit.h"

enum { NIGHT = 20100, STAMP = 1736600000, WALLET = 7 };

static const char IBAN[] = "XX00TEST0000000000000001";

typedef struct kind_pair {
    uint16_t type;
    uint16_t kind;
} kind_pair;

static const kit_record *one_record(ctest_t *test, kind_pair pair, const void *payload, uint32_t bytes) {
    int found = kit_one(pair.type, payload, bytes, pair.kind);
    CHECK(test, found >= 0);
    return found < 0 ? &convert_money_kit_records[0] : &convert_money_kit_records[found];
}

static void identity(uint8_t *bytes, uint8_t seed) {
    for (uint8_t index = 0; index < OLD_BANK_ID_BYTES; index++) bytes[index] = (uint8_t)(seed + index * 3u);
}

static void same_bytes(ctest_t *test, kind_pair pair, const void *old, uint32_t bytes) {
    const kit_record *record = one_record(test, pair, old, bytes);
    CHECK_EQ_U64(test, record->bytes, bytes);
    CHECK_EQ_MEM(test, record->copy, bytes, old, bytes);
}

static void t_cardpay_sale_set_keeps_its_bytes(ctest_t *test) {
    old_cardpay_sale_t old;
    memset(&old, 0, sizeof old);
    identity(old.sale_id, 1);
    old.ins_utc = STAMP;
    old.night = NIGHT;
    old.amount_cents = -2500;
    old.tip_cents = 300;
    old.commission_cents = 41;
    old.terminal = 2;
    old.status = 1;
    old.type = 1;
    old.flags = 1;
    same_bytes(test, (kind_pair){OLD_CARDPAY_SALE_SET, BANK_CARDPAY_SALE_SET}, &old, sizeof old);
}

static void t_cardpay_taken_up_to_keeps_its_mark(ctest_t *test) {
    old_cardpay_taken_up_to_t old = {STAMP};
    same_bytes(test, (kind_pair){OLD_CARDPAY_TAKEN_UP_TO, BANK_CARDPAY_TAKEN_UP_TO}, &old, sizeof old);
}

static void t_cardpay_rejected_maps_each_command(ctest_t *test) {
    for (uint16_t command = 0; command < 2; command++) {
        old_cardpay_rejected_t old;
        bank_cardpay_rejected event;
        memset(&old, 0, sizeof old);
        identity(old.sale, 2);
        old.night = NIGHT;
        old.command = (uint16_t)(OLD_CARDPAY_PUT_SALE + command);
        old.reason = 3;
        memcpy(&event, one_record(test, (kind_pair){OLD_CARDPAY_REJECTED, BANK_CARDPAY_REJECTED}, &old, sizeof old)->copy, sizeof event);
        CHECK_EQ_U64(test, event.command, command + 1u);
        CHECK_EQ_U64(test, event.reason, 3);
        CHECK_EQ_MEM(test, event.sale, sizeof event.sale, old.sale, sizeof old.sale);
    }
}

static void t_wallet_balance_set_keeps_its_bytes(ctest_t *test) {
    old_wallet_balance_t old;
    memset(&old, 0, sizeof old);
    old.wallet = WALLET;
    old.amount_cents = -150000;
    old.available_cents = 50000;
    old.overdraft_cents = 200000;
    old.changed_utc = STAMP;
    old.currency = 999;
    old.primary = 1;
    same_bytes(test, (kind_pair){OLD_WALLET_BALANCE_SET, BANK_WALLET_BALANCE_SET}, &old, sizeof old);
}

static void t_wallet_beneficiary_set_keeps_its_bytes(ctest_t *test) {
    old_wallet_beneficiary_t old;
    memset(&old, 0, sizeof old);
    identity(old.account, 4);
    identity(old.prev_account, 5);
    memcpy(old.iban, IBAN, sizeof IBAN - 1u);
    old.iban_len = sizeof IBAN - 1u;
    old.flags = 1;
    old.currency = 999;
    same_bytes(test, (kind_pair){OLD_WALLET_BENEFICIARY_SET, BANK_WALLET_BENEFICIARY_SET}, &old, sizeof old);
}

static void t_wallet_beneficiary_named_keeps_its_bytes(ctest_t *test) {
    old_wallet_name_t old;
    memset(&old, 0, sizeof old);
    identity(old.account, 4);
    old.field = 1;
    old.len = 12;
    memcpy(old.text, "Test Company", 12);
    same_bytes(test, (kind_pair){OLD_WALLET_BENEFICIARY_NAMED, BANK_WALLET_BENEFICIARY_NAMED}, &old, sizeof old);
}

static void t_wallet_txn_set_keeps_its_bytes(ctest_t *test) {
    old_wallet_txn_t old;
    memset(&old, 0, sizeof old);
    identity(old.txn_id, 6);
    old.created_utc = STAMP;
    old.amount_cents = -1999999999;
    old.balance_after_cents = 1999999999;
    old.wallet = WALLET;
    old.subtype = 3;
    old.type = 2;
    old.text_len = 9;
    memcpy(old.text, "card fees", 9);
    same_bytes(test, (kind_pair){OLD_WALLET_TXN_SET, BANK_WALLET_TXN_SET}, &old, sizeof old);
}

static void t_wallet_rejected_maps_each_command(ctest_t *test) {
    for (uint16_t command = 0; command < 4; command++) {
        old_wallet_rejected_t old;
        bank_wallet_rejected event;
        memset(&old, 0, sizeof old);
        identity(old.record, 8);
        old.command = (uint16_t)(OLD_WALLET_PUT_BALANCE + command);
        old.reason = 5;
        memcpy(&event, one_record(test, (kind_pair){OLD_WALLET_REJECTED, BANK_WALLET_REJECTED}, &old, sizeof old)->copy, sizeof event);
        CHECK_EQ_U64(test, event.command, command + 1u);
        CHECK_EQ_U64(test, event.reason, 5);
    }
}

CTEST_SUITE("money_convert_bank", {"cardpay_sale_set_keeps_its_bytes", t_cardpay_sale_set_keeps_its_bytes},
            {"cardpay_taken_up_to_keeps_its_mark", t_cardpay_taken_up_to_keeps_its_mark},
            {"cardpay_rejected_maps_each_command", t_cardpay_rejected_maps_each_command},
            {"wallet_balance_set_keeps_its_bytes", t_wallet_balance_set_keeps_its_bytes},
            {"wallet_beneficiary_set_keeps_its_bytes", t_wallet_beneficiary_set_keeps_its_bytes},
            {"wallet_beneficiary_named_keeps_its_bytes", t_wallet_beneficiary_named_keeps_its_bytes},
            {"wallet_txn_set_keeps_its_bytes", t_wallet_txn_set_keeps_its_bytes},
            {"wallet_rejected_maps_each_command", t_wallet_rejected_maps_each_command})
