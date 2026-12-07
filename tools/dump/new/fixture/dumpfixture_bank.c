#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "tools/convert/money/old/old_bank.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum {
    UTC_OFFSET = 7200,
    SALE_FINISHED = 1,
    SALE_TILL = 1,
    REJECT_BAD_TIME = 4,
    NAME_PAYEE = 1,
    NAME_FRIENDLY = 2,
    WALLET_BAD_AMOUNT = 3,
    PAID_BY_WALLET = 2,
    PAYREQ_UNKNOWN = 5,
    EURO = 978,
    TERMINAL = 7001,
    WALLET = 77,
    RECORDER = 3,
    MARKER = 4,
    ID_MARK = 0xb7
};

static const char example_iban[] = "BG80BNBG96611020345678";

static void fill_id(uint8_t identifier[OLD_BANK_ID_BYTES], unsigned number) {
    memset(identifier, 0, OLD_BANK_ID_BYTES);
    identifier[0] = ID_MARK;
    identifier[OLD_BANK_ID_BYTES - 1u] = (uint8_t)number;
}

static void card_sale(unsigned number, int32_t night, int32_t amount, int32_t tip) {
    old_cardpay_sale_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.sale_id, number);
    payload.ins_utc = eutime_night_start_utc(night, UTC_OFFSET) + 4000 + (int64_t)number;
    payload.night = night;
    payload.amount_cents = amount;
    payload.tip_cents = tip;
    payload.commission_cents = amount / 50;
    payload.terminal = TERMINAL;
    payload.status = SALE_FINISHED;
    payload.type = 1;
    payload.flags = SALE_TILL;
    fixture_fact(OLD_CARDPAY_SALE_SET, &payload, sizeof payload);
}

static void card_rest(void) {
    old_cardpay_taken_up_to_t taken = {FIXTURE_FIRST_TIME + 100000};
    old_cardpay_rejected_t rejected;
    fixture_fact(OLD_CARDPAY_TAKEN_UP_TO, &taken, sizeof taken);
    memset(&rejected, 0, sizeof rejected);
    fill_id(rejected.sale, 3);
    rejected.night = FIXTURE_FIRST_DAY;
    rejected.command = OLD_CARDPAY_PUT_TAKEN_UP_TO;
    rejected.reason = REJECT_BAD_TIME;
    fixture_fact(OLD_CARDPAY_REJECTED, &rejected, sizeof rejected);
}

static void balance(uint64_t wallet, int64_t amount, int64_t available) {
    old_wallet_balance_t payload;
    memset(&payload, 0, sizeof payload);
    payload.wallet = wallet;
    payload.amount_cents = amount;
    payload.available_cents = available;
    payload.overdraft_cents = 500;
    payload.changed_utc = FIXTURE_FIRST_TIME;
    payload.currency = EURO;
    payload.primary = 1;
    fixture_fact(OLD_WALLET_BALANCE_SET, &payload, sizeof payload);
}

static void payee_name(unsigned number, uint8_t field, const char *name) {
    old_wallet_name_t text;
    memset(&text, 0, sizeof text);
    fill_id(text.account, number);
    text.field = field;
    text.len = (uint8_t)strlen(name);
    memcpy(text.text, name, strlen(name));
    fixture_fact(OLD_WALLET_BENEFICIARY_NAMED, &text, sizeof text);
}

static void payee(unsigned number, const char *name, const char *friendly) {
    old_wallet_beneficiary_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.account, number);
    memcpy(payload.iban, example_iban, strlen(example_iban));
    payload.iban_len = (uint8_t)strlen(example_iban);
    payload.currency = EURO;
    fixture_fact(OLD_WALLET_BENEFICIARY_SET, &payload, sizeof payload);
    payee_name(number, NAME_PAYEE, name);
    payee_name(number, NAME_FRIENDLY, friendly);
}

static void txn(unsigned number, uint64_t wallet, int64_t amount, const char *words) {
    old_wallet_txn_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.txn_id, number);
    payload.created_utc = FIXTURE_FIRST_TIME + (int64_t)number * 60;
    payload.amount_cents = amount;
    payload.balance_after_cents = 100000 + amount;
    payload.wallet = wallet;
    payload.subtype = 12;
    payload.type = 2;
    payload.text_len = (uint8_t)strlen(words);
    memcpy(payload.text, words, strlen(words));
    fixture_fact(OLD_WALLET_TXN_SET, &payload, sizeof payload);
}

static void wallet_rejected(unsigned number) {
    old_wallet_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.record, number);
    payload.command = OLD_WALLET_PUT_TXN;
    payload.reason = WALLET_BAD_AMOUNT;
    fixture_fact(OLD_WALLET_REJECTED, &payload, sizeof payload);
}

static void request(uint32_t number, int32_t amount, const char *reason) {
    old_payreq_request_t payload;
    memset(&payload, 0, sizeof payload);
    payload.request = number;
    payload.requested_by = RECORDER;
    payload.requested_utc = FIXTURE_FIRST_TIME;
    payload.amount_cents = amount;
    payload.due_day = FIXTURE_FIRST_DAY + 7;
    payload.reason_len = (uint16_t)strlen(reason);
    payload.iban_len = (uint8_t)strlen(example_iban);
    memcpy(payload.iban, example_iban, strlen(example_iban));
    fixture_fact(OLD_PAYREQ_ADDED, &payload, sizeof payload);
    fixture_parts(OLD_PAYREQ_REASON_SET, number, OLD_PAYREQ_FIELD_REASON, reason);
}

static void request_paid(uint32_t number, unsigned wallet_txn) {
    old_payreq_paid_t payload;
    memset(&payload, 0, sizeof payload);
    payload.request = number;
    payload.marked_by = MARKER;
    payload.marked_utc = FIXTURE_FIRST_TIME + 3600;
    payload.paid_day = FIXTURE_FIRST_DAY;
    payload.paid_by = PAID_BY_WALLET;
    fill_id(payload.txn, wallet_txn);
    fixture_fact(OLD_PAYREQ_PAYMENT_MARKED, &payload, sizeof payload);
}

static void request_rejected(uint32_t number) {
    old_payreq_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.request = number;
    payload.command = OLD_PAYREQ_CANCEL;
    payload.reason = PAYREQ_UNKNOWN;
    fixture_fact(OLD_PAYREQ_REJECTED, &payload, sizeof payload);
}

void fixture_bank(void) {
    card_sale(1, FIXTURE_FIRST_DAY, 2500, 200);
    card_sale(2, FIXTURE_FIRST_DAY, 1500, 0);
    card_rest();
    balance(WALLET, 100000, 90000);
    payee(1, "Payee One", "Friendly");
    txn(2, WALLET, -1200, "rent");
    txn(1, WALLET, 5000, "top up");
    wallet_rejected(5);
    request(1, 12000, "Supplier invoice for the spring delivery of glasses and the two crates of lemons");
    request(2, 3000, "Sound hire");
    fixture_cut_money_texts(true);
    request(3, 4500, "Deposit for the stage lights of the autumn weekend, the tail of this reason is cut off");
    fixture_cut_money_texts(false);
    request_paid(1, 2);
    request_rejected(4);
}
