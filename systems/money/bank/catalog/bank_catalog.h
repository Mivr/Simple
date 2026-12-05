#ifndef SYSTEMS_MONEY_BANK_CATALOG_BANK_CATALOG_H
#define SYSTEMS_MONEY_BANK_CATALOG_BANK_CATALOG_H

#include <stddef.h>
#include <stdint.h>
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"
#include "systems/money/bank/catalog/bank_calls.h"
#include "systems/money/bank/catalog/bank_facts.h"
#include "systems/money/bank/catalog/bank_limits.h"

enum { BANK_SCOPE = 3 };

enum {
    BANK_CARDPAY_PUT_SALE = BANK_SCOPE * EV_SCOPE_KINDS + 0,
    BANK_CARDPAY_PUT_TAKEN_UP_TO = BANK_SCOPE * EV_SCOPE_KINDS + 1,
    BANK_CARDPAY_SALE_SET = BANK_SCOPE * EV_SCOPE_KINDS + 2,
    BANK_CARDPAY_TAKEN_UP_TO = BANK_SCOPE * EV_SCOPE_KINDS + 3,
    BANK_CARDPAY_REJECTED = BANK_SCOPE * EV_SCOPE_KINDS + 4,
    BANK_WALLET_PUT_BALANCE = BANK_SCOPE * EV_SCOPE_KINDS + 5,
    BANK_WALLET_PUT_BENEFICIARY = BANK_SCOPE * EV_SCOPE_KINDS + 6,
    BANK_WALLET_PUT_BENEFICIARY_NAME = BANK_SCOPE * EV_SCOPE_KINDS + 7,
    BANK_WALLET_PUT_TXN = BANK_SCOPE * EV_SCOPE_KINDS + 8,
    BANK_WALLET_BALANCE_SET = BANK_SCOPE * EV_SCOPE_KINDS + 9,
    BANK_WALLET_BENEFICIARY_SET = BANK_SCOPE * EV_SCOPE_KINDS + 10,
    BANK_WALLET_BENEFICIARY_NAMED = BANK_SCOPE * EV_SCOPE_KINDS + 11,
    BANK_WALLET_TXN_SET = BANK_SCOPE * EV_SCOPE_KINDS + 12,
    BANK_WALLET_REJECTED = BANK_SCOPE * EV_SCOPE_KINDS + 13,
    BANK_PAYREQ_REQUEST = BANK_SCOPE * EV_SCOPE_KINDS + 14,
    BANK_PAYREQ_MARK_PAID = BANK_SCOPE * EV_SCOPE_KINDS + 15,
    BANK_PAYREQ_CANCEL = BANK_SCOPE * EV_SCOPE_KINDS + 16,
    BANK_PAYREQ_ADDED = BANK_SCOPE * EV_SCOPE_KINDS + 17,
    BANK_PAYREQ_REASON_SET = BANK_SCOPE * EV_SCOPE_KINDS + 18,
    BANK_PAYREQ_PAYMENT_MARKED = BANK_SCOPE * EV_SCOPE_KINDS + 19,
    BANK_PAYREQ_CANCEL_RECORDED = BANK_SCOPE * EV_SCOPE_KINDS + 20,
    BANK_PAYREQ_REJECTED = BANK_SCOPE * EV_SCOPE_KINDS + 21,
    BANK_ANSWERED_CARD = BANK_SCOPE * EV_SCOPE_KINDS + 22,
    BANK_ANSWERED_REQUESTS = BANK_SCOPE * EV_SCOPE_KINDS + 23,
    BANK_RAISE_REFUSED = BANK_SCOPE * EV_SCOPE_KINDS + 24,
    BANK_CLOCK_TICK = BANK_SCOPE * EV_SCOPE_KINDS + 25,
    BANK_CALL_ASKED = BANK_SCOPE * EV_SCOPE_KINDS + 26,
    BANK_CALL_REPLY = BANK_SCOPE * EV_SCOPE_KINDS + 27,
    BANK_DECLARE_ROW = BANK_SCOPE * EV_SCOPE_KINDS + 28,
    BANK_CLOCK_WAKE = BANK_SCOPE * EV_SCOPE_KINDS + 29
};

enum { BANK_OWN_ENTRIES = 25, BANK_LIBRARIES = 3, BANK_ENTRIES = 30, BANK_TOOLS = 6 };

extern const ev_entry bank_cardpay_put_sale_entry;
extern const ev_entry bank_cardpay_put_taken_up_to_entry;
extern const ev_entry bank_cardpay_sale_set_entry;
extern const ev_entry bank_cardpay_taken_up_to_entry;
extern const ev_entry bank_cardpay_rejected_entry;
extern const ev_entry bank_wallet_put_balance_entry;
extern const ev_entry bank_wallet_put_beneficiary_entry;
extern const ev_entry bank_wallet_put_beneficiary_name_entry;
extern const ev_entry bank_wallet_put_txn_entry;
extern const ev_entry bank_wallet_balance_set_entry;
extern const ev_entry bank_wallet_beneficiary_set_entry;
extern const ev_entry bank_wallet_beneficiary_named_entry;
extern const ev_entry bank_wallet_txn_set_entry;
extern const ev_entry bank_wallet_rejected_entry;
extern const ev_entry bank_payreq_request_entry;
extern const ev_entry bank_payreq_mark_paid_entry;
extern const ev_entry bank_payreq_cancel_entry;
extern const ev_entry bank_payreq_added_entry;
extern const ev_entry bank_payreq_reason_set_entry;
extern const ev_entry bank_payreq_payment_marked_entry;
extern const ev_entry bank_payreq_cancel_recorded_entry;
extern const ev_entry bank_payreq_rejected_entry;
extern const ev_entry bank_answered_card_entry;
extern const ev_entry bank_answered_requests_entry;
extern const ev_entry bank_raise_refused_entry;
extern const ev_catalog bank_catalog;
extern const declare_tool bank_rows[];
extern const declare_table bank_table;

#endif
