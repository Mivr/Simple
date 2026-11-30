#include <string.h>

#include "systems/club/bank/wallet/src/wallet_internal.h"

bool wallet_bytes_zero(const void *bytes, size_t len) {
    const uint8_t *cursor = bytes;
    size_t index;
    for (index = 0; index < len; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

bool wallet_id_zero(const uint8_t account[CLUB_ID_BYTES]) { return wallet_bytes_zero(account, CLUB_ID_BYTES); }

int wallet_id_order(const uint8_t left[CLUB_ID_BYTES], const uint8_t right[CLUB_ID_BYTES]) {
    return memcmp(left, right, CLUB_ID_BYTES);
}

int wallet_text_order(core_str_t left, core_str_t right) {
    size_t shorter = left.len < right.len ? left.len : right.len;
    int order = shorter == 0 ? 0 : memcmp(left.ptr, right.ptr, shorter);
    if (order != 0) return order;
    if (left.len == right.len) return 0;
    return left.len < right.len ? -1 : 1;
}

static bool amount_ok(int64_t cents) { return cents >= -WALLET_BALANCE_MAX_CENTS && cents <= WALLET_BALANCE_MAX_CENTS; }

static bool text_tail_zero(const char *text, size_t len, size_t cap) {
    return len <= cap && wallet_bytes_zero(text + len, cap - len);
}

uint8_t wallet_balance_problem(const wallet_balance_t *balance) {
    if (balance->wallet == 0 || balance->currency == 0 || balance->currency > WALLET_CURRENCY_MAX) {
        return WALLET_REJECT_BAD_FIELD;
    }
    if (balance->primary > 1 || !wallet_bytes_zero(balance->reserved, sizeof balance->reserved)) {
        return WALLET_REJECT_BAD_FIELD;
    }
    if (!amount_ok(balance->amount_cents) || !amount_ok(balance->available_cents) ||
        !amount_ok(balance->overdraft_cents)) {
        return WALLET_REJECT_BAD_AMOUNT;
    }
    if (balance->changed_utc <= 0) return WALLET_REJECT_BAD_TIME;
    return WALLET_VALID;
}

uint8_t wallet_beneficiary_problem(const wallet_beneficiary_t *beneficiary, uint8_t allowed_flags) {
    core_str_t iban = {beneficiary->iban, beneficiary->iban_len};
    if ((beneficiary->flags & (uint8_t)~allowed_flags) != 0 || beneficiary->currency > WALLET_CURRENCY_MAX) {
        return WALLET_REJECT_BAD_FIELD;
    }
    if (!wallet_bytes_zero(beneficiary->reserved, sizeof beneficiary->reserved)) return WALLET_REJECT_BAD_FIELD;
    if (beneficiary->iban_len < WALLET_IBAN_MIN || beneficiary->iban_len > WALLET_IBAN_MAX) {
        return WALLET_REJECT_BAD_IBAN;
    }
    if (!text_tail_zero(beneficiary->iban, beneficiary->iban_len, WALLET_IBAN_MAX) || !wallet_iban_ok(iban)) {
        return WALLET_REJECT_BAD_IBAN;
    }
    return WALLET_VALID;
}

static bool printable(const char *text, size_t len) {
    size_t index;
    for (index = 0; index < len; index++) {
        if ((uint8_t)text[index] < WALLET_TEXT_LOWEST) return false;
    }
    return true;
}

uint8_t wallet_name_problem(const wallet_name_t *name) {
    if (name->field != WALLET_NAME_BENEFICIARY && name->field != WALLET_NAME_FRIENDLY) return WALLET_REJECT_BAD_FIELD;
    if (name->flags > WALLET_NAME_FLAG_CUT || name->len > WALLET_NAME_MAX || name->reserved != 0) {
        return WALLET_REJECT_BAD_FIELD;
    }
    if (!text_tail_zero(name->text, name->len, WALLET_NAME_MAX) || !printable(name->text, name->len)) {
        return WALLET_REJECT_BAD_FIELD;
    }
    return WALLET_VALID;
}

uint8_t wallet_txn_problem(const wallet_txn_t *txn) {
    if (wallet_id_zero(txn->txn_id) || txn->text_len > WALLET_TXN_TEXT_MAX) return WALLET_REJECT_BAD_FIELD;
    if (!text_tail_zero(txn->text, txn->text_len, WALLET_TXN_TEXT_MAX)) return WALLET_REJECT_BAD_FIELD;
    if (!amount_ok(txn->amount_cents) || !amount_ok(txn->balance_after_cents)) return WALLET_REJECT_BAD_AMOUNT;
    if (txn->created_utc <= 0) return WALLET_REJECT_BAD_TIME;
    return WALLET_VALID;
}
