#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "systems/money/bank/wallet/src/wallet_glue.h"

bool wallet_bytes_zero(const void *bytes, size_t count) {
    const uint8_t *cursor = bytes;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

bool wallet_account_zero(const uint8_t account[BANK_ID_BYTES]) {
    return wallet_bytes_zero(account, BANK_ID_BYTES);
}

int wallet_account_order(const uint8_t left[BANK_ID_BYTES], const uint8_t right[BANK_ID_BYTES]) {
    return memcmp(left, right, BANK_ID_BYTES);
}

int wallet_text_order(core_str_t left, core_str_t right) {
    size_t shorter = left.len < right.len ? left.len : right.len;
    int order = shorter == 0 ? 0 : memcmp(left.ptr, right.ptr, shorter);
    if (order != 0) return order;
    if (left.len == right.len) return 0;
    return left.len < right.len ? -1 : 1;
}

static bool amount_ok(int64_t cents) {
    return cents >= -BANK_BALANCE_MAX_CENTS && cents <= BANK_BALANCE_MAX_CENTS;
}

static bool text_tail_zero(const char *text, size_t length, size_t cap) {
    return length <= cap && wallet_bytes_zero(text + length, cap - length);
}

static bool balance_fields_ok(const bank_wallet_balance *balance) {
    if (balance->wallet == 0 || balance->currency == 0 || balance->currency > BANK_CURRENCY_MAX) return false;
    return balance->primary <= 1 && wallet_bytes_zero(balance->reserved, sizeof balance->reserved);
}

static bool balance_amounts_ok(const bank_wallet_balance *balance) {
    return amount_ok(balance->amount_cents) && amount_ok(balance->available_cents) && amount_ok(balance->overdraft_cents);
}

uint8_t wallet_balance_problem(const bank_wallet_balance *balance) {
    if (!balance_fields_ok(balance)) return BANK_WALLET_REJECT_BAD_FIELD;
    if (!balance_amounts_ok(balance)) return BANK_WALLET_REJECT_BAD_AMOUNT;
    if (balance->changed_utc <= 0) return BANK_WALLET_REJECT_BAD_TIME;
    return WALLET_NO_PROBLEM;
}

uint8_t wallet_beneficiary_problem(const bank_wallet_beneficiary *beneficiary, uint8_t allowed_flags) {
    core_str_t iban = {beneficiary->iban, beneficiary->iban_len};
    if ((beneficiary->flags & (uint8_t)~allowed_flags) != 0 || beneficiary->currency > BANK_CURRENCY_MAX) {
        return BANK_WALLET_REJECT_BAD_FIELD;
    }
    if (!wallet_bytes_zero(beneficiary->reserved, sizeof beneficiary->reserved)) return BANK_WALLET_REJECT_BAD_FIELD;
    if (beneficiary->iban_len < BANK_IBAN_MIN || beneficiary->iban_len > BANK_IBAN_MAX) return BANK_WALLET_REJECT_BAD_IBAN;
    if (!text_tail_zero(beneficiary->iban, beneficiary->iban_len, BANK_IBAN_MAX)) return BANK_WALLET_REJECT_BAD_IBAN;
    return argcode_iban_valid(iban) ? WALLET_NO_PROBLEM : BANK_WALLET_REJECT_BAD_IBAN;
}

static bool printable(const char *text, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if ((uint8_t)text[index] < WALLET_TEXT_LOWEST) return false;
    }
    return true;
}

static bool name_fields_ok(const bank_wallet_name *name) {
    if (name->field != BANK_NAME_BENEFICIARY && name->field != BANK_NAME_FRIENDLY) return false;
    return name->flags <= BANK_NAME_CUT && name->len <= BANK_NAME_MAX && name->reserved == 0;
}

uint8_t wallet_name_problem(const bank_wallet_name *name) {
    if (!name_fields_ok(name)) return BANK_WALLET_REJECT_BAD_FIELD;
    if (!text_tail_zero(name->text, name->len, BANK_NAME_MAX) || !printable(name->text, name->len)) {
        return BANK_WALLET_REJECT_BAD_FIELD;
    }
    return WALLET_NO_PROBLEM;
}

uint8_t wallet_txn_problem(const bank_wallet_txn *txn) {
    if (wallet_account_zero(txn->txn_id) || txn->text_len > BANK_TXN_TEXT_MAX) return BANK_WALLET_REJECT_BAD_FIELD;
    if (!text_tail_zero(txn->text, txn->text_len, BANK_TXN_TEXT_MAX)) return BANK_WALLET_REJECT_BAD_FIELD;
    if (!amount_ok(txn->amount_cents) || !amount_ok(txn->balance_after_cents)) return BANK_WALLET_REJECT_BAD_AMOUNT;
    if (txn->created_utc <= 0) return BANK_WALLET_REJECT_BAD_TIME;
    return WALLET_NO_PROBLEM;
}
