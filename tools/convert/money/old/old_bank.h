#ifndef TOOLS_CONVERT_MONEY_OLD_OLD_BANK_H
#define TOOLS_CONVERT_MONEY_OLD_OLD_BANK_H

#include <stddef.h>
#include <stdint.h>

enum {
    OLD_BANK_VERSION = 1,
    OLD_BANK_ID_BYTES = 16,
    OLD_BANK_IBAN_BYTES = 34,
    OLD_BANK_NAME_BYTES = 52,
    OLD_BANK_TXN_TEXT_BYTES = 20,
    OLD_PAYREQ_FIELD_REASON = 1
};

enum {
    OLD_CARDPAY_PUT_SALE = 0x0C00,
    OLD_CARDPAY_PUT_TAKEN_UP_TO = 0x0C01,
    OLD_CARDPAY_SALE_SET = 0x0C40,
    OLD_CARDPAY_TAKEN_UP_TO = 0x0C41,
    OLD_CARDPAY_REJECTED = 0x0C42
};

enum {
    OLD_WALLET_PUT_BALANCE = 0x0C08,
    OLD_WALLET_PUT_TXN = 0x0C0B,
    OLD_WALLET_BALANCE_SET = 0x0C48,
    OLD_WALLET_BENEFICIARY_SET = 0x0C49,
    OLD_WALLET_BENEFICIARY_NAMED = 0x0C4A,
    OLD_WALLET_TXN_SET = 0x0C4B,
    OLD_WALLET_REJECTED = 0x0C4C
};

enum {
    OLD_PAYREQ_REQUEST = 0x0C10,
    OLD_PAYREQ_CANCEL = 0x0C13,
    OLD_PAYREQ_ADDED = 0x0C50,
    OLD_PAYREQ_REASON_SET = 0x0C51,
    OLD_PAYREQ_PAYMENT_MARKED = 0x0C52,
    OLD_PAYREQ_CANCEL_RECORDED = 0x0C53,
    OLD_PAYREQ_REJECTED = 0x0C54
};

typedef struct old_cardpay_sale_t {
    uint8_t sale_id[OLD_BANK_ID_BYTES];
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
} old_cardpay_sale_t;

typedef struct old_cardpay_taken_up_to_t {
    int64_t up_to_utc;
} old_cardpay_taken_up_to_t;

typedef struct old_cardpay_rejected_t {
    uint8_t sale[OLD_BANK_ID_BYTES];
    int32_t night;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} old_cardpay_rejected_t;

typedef struct old_wallet_balance_t {
    uint64_t wallet;
    int64_t amount_cents;
    int64_t available_cents;
    int64_t overdraft_cents;
    int64_t changed_utc;
    uint16_t currency;
    uint8_t primary;
    uint8_t reserved[5];
} old_wallet_balance_t;

typedef struct old_wallet_beneficiary_t {
    uint8_t account[OLD_BANK_ID_BYTES];
    uint8_t prev_account[OLD_BANK_ID_BYTES];
    char iban[OLD_BANK_IBAN_BYTES];
    uint8_t iban_len;
    uint8_t flags;
    uint16_t currency;
    uint8_t reserved[2];
} old_wallet_beneficiary_t;

typedef struct old_wallet_name_t {
    uint8_t account[OLD_BANK_ID_BYTES];
    uint8_t field;
    uint8_t flags;
    uint8_t len;
    uint8_t reserved;
    char text[OLD_BANK_NAME_BYTES];
} old_wallet_name_t;

typedef struct old_wallet_txn_t {
    uint8_t txn_id[OLD_BANK_ID_BYTES];
    int64_t created_utc;
    int64_t amount_cents;
    int64_t balance_after_cents;
    uint64_t wallet;
    uint16_t subtype;
    uint8_t type;
    uint8_t text_len;
    char text[OLD_BANK_TXN_TEXT_BYTES];
} old_wallet_txn_t;

typedef struct old_wallet_rejected_t {
    uint8_t record[OLD_BANK_ID_BYTES];
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t reserved2;
} old_wallet_rejected_t;

typedef struct old_payreq_request_t {
    uint32_t request;
    uint32_t requested_by;
    int64_t requested_utc;
    int32_t amount_cents;
    int32_t due_day;
    uint16_t reason_len;
    uint8_t iban_len;
    uint8_t reserved;
    char iban[OLD_BANK_IBAN_BYTES];
    uint8_t reserved2[10];
} old_payreq_request_t;

typedef struct old_payreq_paid_t {
    uint32_t request;
    uint32_t marked_by;
    int64_t marked_utc;
    int32_t paid_day;
    uint8_t paid_by;
    uint8_t reserved[3];
    uint8_t txn[OLD_BANK_ID_BYTES];
} old_payreq_paid_t;

typedef struct old_payreq_cancel_t {
    uint32_t request;
    uint32_t cancelled_by;
    int64_t cancelled_utc;
} old_payreq_cancel_t;

typedef struct old_payreq_rejected_t {
    uint32_t request;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved[9];
} old_payreq_rejected_t;

_Static_assert(sizeof(old_cardpay_sale_t) == 48, "the old card sale is 48 bytes");
_Static_assert(offsetof(old_cardpay_sale_t, ins_utc) == 16, "old_cardpay_sale_t.ins_utc is at 16");
_Static_assert(offsetof(old_cardpay_sale_t, status) == 44, "old_cardpay_sale_t.status is at 44");
_Static_assert(sizeof(old_cardpay_taken_up_to_t) == 8, "the old card mark is 8 bytes");
_Static_assert(sizeof(old_cardpay_rejected_t) == 24, "the old card rejection is 24 bytes");
_Static_assert(offsetof(old_cardpay_rejected_t, command) == 20, "old_cardpay_rejected_t.command is at 20");
_Static_assert(sizeof(old_wallet_balance_t) == 48, "the old balance is 48 bytes");
_Static_assert(offsetof(old_wallet_balance_t, currency) == 40, "old_wallet_balance_t.currency is at 40");
_Static_assert(sizeof(old_wallet_beneficiary_t) == 72, "the old beneficiary is 72 bytes");
_Static_assert(offsetof(old_wallet_beneficiary_t, iban_len) == 66, "old_wallet_beneficiary_t.iban_len is at 66");
_Static_assert(sizeof(old_wallet_name_t) == 72, "the old name is 72 bytes");
_Static_assert(offsetof(old_wallet_name_t, text) == 20, "old_wallet_name_t.text is at 20");
_Static_assert(sizeof(old_wallet_txn_t) == 72, "the old transaction is 72 bytes");
_Static_assert(offsetof(old_wallet_txn_t, text) == 52, "old_wallet_txn_t.text is at 52");
_Static_assert(sizeof(old_wallet_rejected_t) == 24, "the old wallet rejection is 24 bytes");
_Static_assert(offsetof(old_wallet_rejected_t, command) == 16, "old_wallet_rejected_t.command is at 16");
_Static_assert(sizeof(old_payreq_request_t) == 72, "the old request is 72 bytes");
_Static_assert(offsetof(old_payreq_request_t, amount_cents) == 16, "old_payreq_request_t.amount_cents is at 16");
_Static_assert(offsetof(old_payreq_request_t, reason_len) == 24, "old_payreq_request_t.reason_len is at 24");
_Static_assert(offsetof(old_payreq_request_t, iban) == 28, "old_payreq_request_t.iban is at 28");
_Static_assert(offsetof(old_payreq_request_t, reserved2) == 62, "old_payreq_request_t.reserved2 is at 62");
_Static_assert(sizeof(old_payreq_paid_t) == 40, "the old payment mark is 40 bytes");
_Static_assert(offsetof(old_payreq_paid_t, paid_day) == 16, "old_payreq_paid_t.paid_day is at 16");
_Static_assert(offsetof(old_payreq_paid_t, txn) == 24, "old_payreq_paid_t.txn is at 24");
_Static_assert(sizeof(old_payreq_cancel_t) == 16, "the old cancel is 16 bytes");
_Static_assert(sizeof(old_payreq_rejected_t) == 16, "the old request rejection is 16 bytes");
_Static_assert(offsetof(old_payreq_rejected_t, reason) == 6, "old_payreq_rejected_t.reason is at 6");

#endif
