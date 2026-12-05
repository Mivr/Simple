#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/bank/wallet/wallet.h"
#include "tools/convert/money/old/old_bank.h"

static void t_cardpay_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_CARDPAY_PUT_SALE, CARDPAY_PUT_SALE);
    CHECK_EQ_U64(test, OLD_CARDPAY_PUT_TAKEN_UP_TO, CARDPAY_PUT_TAKEN_UP_TO);
    CHECK_EQ_U64(test, OLD_CARDPAY_SALE_SET, CARDPAY_SALE_SET);
    CHECK_EQ_U64(test, OLD_CARDPAY_TAKEN_UP_TO, CARDPAY_TAKEN_UP_TO);
    CHECK_EQ_U64(test, OLD_CARDPAY_REJECTED, CARDPAY_REJECTED);
    CHECK_EQ_U64(test, sizeof(old_cardpay_sale_t), sizeof(cardpay_sale_t));
    CHECK_EQ_U64(test, offsetof(old_cardpay_sale_t, amount_cents), offsetof(cardpay_sale_t, amount_cents));
    CHECK_EQ_U64(test, offsetof(old_cardpay_sale_t, commission_cents), offsetof(cardpay_sale_t, commission_cents));
    CHECK_EQ_U64(test, offsetof(old_cardpay_sale_t, status), offsetof(cardpay_sale_t, status));
    CHECK_EQ_U64(test, sizeof(old_cardpay_taken_up_to_t), sizeof(cardpay_taken_up_to_t));
    CHECK_EQ_U64(test, sizeof(old_cardpay_rejected_t), sizeof(cardpay_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_cardpay_rejected_t, command), offsetof(cardpay_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_cardpay_rejected_t, reason), offsetof(cardpay_rejected_t, reason));
}

static void t_wallet_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_WALLET_PUT_BALANCE, WALLET_PUT_BALANCE);
    CHECK_EQ_U64(test, OLD_WALLET_PUT_TXN, WALLET_PUT_TXN);
    CHECK_EQ_U64(test, OLD_WALLET_BALANCE_SET, WALLET_BALANCE_SET);
    CHECK_EQ_U64(test, OLD_WALLET_BENEFICIARY_SET, WALLET_BENEFICIARY_SET);
    CHECK_EQ_U64(test, OLD_WALLET_BENEFICIARY_NAMED, WALLET_BENEFICIARY_NAMED);
    CHECK_EQ_U64(test, OLD_WALLET_TXN_SET, WALLET_TXN_SET);
    CHECK_EQ_U64(test, OLD_WALLET_REJECTED, WALLET_REJECTED);
    CHECK_EQ_U64(test, sizeof(old_wallet_balance_t), sizeof(wallet_balance_t));
    CHECK_EQ_U64(test, offsetof(old_wallet_balance_t, overdraft_cents), offsetof(wallet_balance_t, overdraft_cents));
    CHECK_EQ_U64(test, sizeof(old_wallet_beneficiary_t), sizeof(wallet_beneficiary_t));
    CHECK_EQ_U64(test, offsetof(old_wallet_beneficiary_t, iban_len), offsetof(wallet_beneficiary_t, iban_len));
    CHECK_EQ_U64(test, sizeof(old_wallet_name_t), sizeof(wallet_name_t));
    CHECK_EQ_U64(test, offsetof(old_wallet_name_t, text), offsetof(wallet_name_t, text));
    CHECK_EQ_U64(test, sizeof(old_wallet_txn_t), sizeof(wallet_txn_t));
    CHECK_EQ_U64(test, offsetof(old_wallet_txn_t, balance_after_cents), offsetof(wallet_txn_t, balance_after_cents));
    CHECK_EQ_U64(test, offsetof(old_wallet_txn_t, text), offsetof(wallet_txn_t, text));
    CHECK_EQ_U64(test, sizeof(old_wallet_rejected_t), sizeof(wallet_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_wallet_rejected_t, command), offsetof(wallet_rejected_t, command));
}

static void t_payreq_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_PAYREQ_REQUEST, PAYREQ_REQUEST);
    CHECK_EQ_U64(test, OLD_PAYREQ_CANCEL, PAYREQ_CANCEL);
    CHECK_EQ_U64(test, OLD_PAYREQ_ADDED, PAYREQ_ADDED);
    CHECK_EQ_U64(test, OLD_PAYREQ_REASON_SET, PAYREQ_REASON_SET);
    CHECK_EQ_U64(test, OLD_PAYREQ_PAYMENT_MARKED, PAYREQ_PAYMENT_MARKED);
    CHECK_EQ_U64(test, OLD_PAYREQ_CANCEL_RECORDED, PAYREQ_CANCEL_RECORDED);
    CHECK_EQ_U64(test, OLD_PAYREQ_REJECTED, PAYREQ_REJECTED);
    CHECK_EQ_U64(test, OLD_PAYREQ_FIELD_REASON, PAYREQ_FIELD_REASON);
    CHECK_EQ_U64(test, sizeof(old_payreq_request_t), sizeof(payreq_request_t));
    CHECK_EQ_U64(test, offsetof(old_payreq_request_t, requested_utc), offsetof(payreq_request_t, requested_utc));
    CHECK_EQ_U64(test, offsetof(old_payreq_request_t, reason_len), offsetof(payreq_request_t, reason_len));
    CHECK_EQ_U64(test, offsetof(old_payreq_request_t, iban), offsetof(payreq_request_t, iban));
    CHECK_EQ_U64(test, offsetof(old_payreq_request_t, reserved2), offsetof(payreq_request_t, reserved2));
    CHECK_EQ_U64(test, sizeof(old_payreq_paid_t), sizeof(payreq_paid_t));
    CHECK_EQ_U64(test, offsetof(old_payreq_paid_t, marked_utc), offsetof(payreq_paid_t, marked_utc));
    CHECK_EQ_U64(test, offsetof(old_payreq_paid_t, txn), offsetof(payreq_paid_t, txn));
    CHECK_EQ_U64(test, sizeof(old_payreq_cancel_t), sizeof(payreq_cancel_t));
    CHECK_EQ_U64(test, sizeof(old_payreq_rejected_t), sizeof(payreq_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_payreq_rejected_t, command), offsetof(payreq_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_payreq_rejected_t, reason), offsetof(payreq_rejected_t, reason));
}

CTEST_SUITE("money_convert_bank_layout", {"cardpay_kinds_and_layouts_match_the_old", t_cardpay_kinds_and_layouts_match_the_old},
            {"wallet_kinds_and_layouts_match_the_old", t_wallet_kinds_and_layouts_match_the_old},
            {"payreq_kinds_and_layouts_match_the_old", t_payreq_kinds_and_layouts_match_the_old})
