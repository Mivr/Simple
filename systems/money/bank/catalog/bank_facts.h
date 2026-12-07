#ifndef SYSTEMS_MONEY_BANK_CATALOG_BANK_FACTS_H
#define SYSTEMS_MONEY_BANK_CATALOG_BANK_FACTS_H

#include <stddef.h>
#include <stdint.h>
#include "systems/money/bank/catalog/bank_limits.h"

typedef struct bank_cardpay_sale {
    uint8_t sale_id[BANK_ID_BYTES];
    int64_t ins_utc;
    int32_t night;
    int32_t amount_cents;
    int32_t tip_cents;
    int32_t commission_cents;
    uint32_t terminal;
    uint8_t status;
    uint8_t type;
    uint8_t flags;
    uint8_t reserved;
} bank_cardpay_sale;

typedef struct bank_cardpay_mark {
    int64_t up_to_utc;
} bank_cardpay_mark;

typedef struct bank_cardpay_rejected {
    uint8_t sale[BANK_ID_BYTES];
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} bank_cardpay_rejected;

typedef struct bank_wallet_balance {
    uint64_t wallet;
    int64_t amount_cents;
    int64_t available_cents;
    int64_t overdraft_cents;
    int64_t changed_utc;
    uint16_t currency;
    uint8_t primary;
    uint8_t reserved[5];
} bank_wallet_balance;

typedef struct bank_wallet_beneficiary {
    uint8_t account[BANK_ID_BYTES];
    uint8_t prev_account[BANK_ID_BYTES];
    char iban[BANK_IBAN_MAX];
    uint8_t iban_len;
    uint8_t flags;
    uint16_t currency;
    uint8_t reserved[2];
} bank_wallet_beneficiary;

typedef struct bank_wallet_name {
    uint8_t account[BANK_ID_BYTES];
    uint8_t field;
    uint8_t flags;
    uint8_t len;
    uint8_t reserved;
    char text[BANK_NAME_MAX];
} bank_wallet_name;

typedef struct bank_wallet_txn {
    uint8_t txn_id[BANK_ID_BYTES];
    int64_t created_utc;
    int64_t amount_cents;
    int64_t balance_after_cents;
    uint64_t wallet;
    uint16_t subtype;
    uint8_t type;
    uint8_t text_len;
    char text[BANK_TXN_TEXT_MAX];
} bank_wallet_txn;

typedef struct bank_wallet_rejected {
    uint8_t record[BANK_ID_BYTES];
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t reserved2;
} bank_wallet_rejected;

typedef struct bank_payreq_added {
    uint32_t request;
    uint32_t requested_by;
    int32_t amount_cents;
    int32_t due_day;
    uint16_t reason_len;
    uint8_t iban_len;
    uint8_t text_missing;
    char iban[BANK_IBAN_MAX];
    uint8_t reserved[2];
} bank_payreq_added;

typedef struct bank_payreq_reason_set {
    uint32_t request;
    uint16_t text_bytes;
    uint16_t reserved;
} bank_payreq_reason_set;

typedef struct bank_payreq_payment_marked {
    uint32_t request;
    uint32_t marked_by;
    int32_t paid_day;
    uint8_t paid_by;
    uint8_t reserved[3];
    uint8_t txn[BANK_ID_BYTES];
} bank_payreq_payment_marked;

typedef struct bank_payreq_cancel_recorded {
    uint32_t request;
    uint32_t cancelled_by;
} bank_payreq_cancel_recorded;

typedef struct bank_payreq_rejected {
    uint32_t request;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved[9];
} bank_payreq_rejected;

_Static_assert(sizeof(bank_cardpay_sale) == 48, "bank_cardpay_sale is 48 bytes");
_Static_assert(sizeof(bank_cardpay_mark) == 8, "bank_cardpay_mark is 8 bytes");
_Static_assert(sizeof(bank_cardpay_rejected) == 24, "bank_cardpay_rejected is 24 bytes");
_Static_assert(sizeof(bank_wallet_balance) == 48, "bank_wallet_balance is 48 bytes");
_Static_assert(sizeof(bank_wallet_beneficiary) == 72, "bank_wallet_beneficiary is 72 bytes");
_Static_assert(sizeof(bank_wallet_name) == 72, "bank_wallet_name is 72 bytes");
_Static_assert(sizeof(bank_wallet_txn) == 72, "bank_wallet_txn is 72 bytes");
_Static_assert(sizeof(bank_wallet_rejected) == 24, "bank_wallet_rejected is 24 bytes");
_Static_assert(sizeof(bank_payreq_added) == 56, "bank_payreq_added is 56 bytes");
_Static_assert(sizeof(bank_payreq_reason_set) == 8, "bank_payreq_reason_set is 8 bytes");
_Static_assert(sizeof(bank_payreq_payment_marked) == 32, "bank_payreq_payment_marked is 32 bytes");
_Static_assert(sizeof(bank_payreq_cancel_recorded) == 8, "bank_payreq_cancel_recorded is 8 bytes");
_Static_assert(sizeof(bank_payreq_rejected) == 16, "bank_payreq_rejected is 16 bytes");

#endif
