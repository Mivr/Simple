#include <string.h>

#include "systems/money/bank/wallet/tests/wallet_model.h"

bool wallet_model_zero(const void *bytes, size_t count) {
    const unsigned char *cursor = bytes;
    size_t sum = 0;
    for (size_t index = 0; index < count; index++) sum |= cursor[index];
    return sum == 0;
}

uint32_t model_used(uint32_t count, uint32_t cap) {
    return count > cap ? cap : count;
}

static int letter_or_digit_value(char symbol) {
    if (symbol >= '0' && symbol <= '9') return symbol - '0';
    if (symbol >= 'A' && symbol <= 'Z') return symbol - 'A' + 10;
    return -1;
}

static bool iban_shape(const char *text, size_t length) {
    for (size_t index = 0; index < length; index++) {
        int value = letter_or_digit_value(text[index]);
        bool letter_place = index < 2;
        bool digit_place = index >= 2 && index < 4;
        if (value < 0 || (letter_place && value < 10) || (digit_place && value > 9)) return false;
    }
    return true;
}

bool model_iban_valid(const char *text, size_t length) {
    unsigned remainder = 0;
    if (length < BANK_IBAN_MIN || length > BANK_IBAN_MAX || !iban_shape(text, length)) return false;
    for (size_t index = 0; index < length; index++) {
        int value = letter_or_digit_value(text[(index + 4u) % length]);
        remainder = (value < 10 ? remainder * 10u + (unsigned)value : remainder * 100u + (unsigned)value) % 97u;
    }
    return remainder == 1;
}

static bool amount_ok(int64_t cents) {
    return cents >= -2000000000 && cents <= 2000000000;
}

uint8_t model_balance_problem(const bank_wallet_balance *balance) {
    bool field_bad = balance->wallet == 0 || balance->currency < 1 || balance->currency > 999;
    field_bad = field_bad || balance->primary > 1 || !wallet_model_zero(balance->reserved, sizeof balance->reserved);
    if (field_bad) return BANK_WALLET_REJECT_BAD_FIELD;
    if (!amount_ok(balance->amount_cents) || !amount_ok(balance->available_cents) || !amount_ok(balance->overdraft_cents)) {
        return BANK_WALLET_REJECT_BAD_AMOUNT;
    }
    return balance->changed_utc < 1 ? BANK_WALLET_REJECT_BAD_TIME : 0;
}

uint8_t model_beneficiary_problem(const bank_wallet_beneficiary *beneficiary, uint8_t allowed) {
    size_t length = beneficiary->iban_len;
    if ((beneficiary->flags & ~allowed) != 0 || beneficiary->currency > 999) return BANK_WALLET_REJECT_BAD_FIELD;
    if (!wallet_model_zero(beneficiary->reserved, sizeof beneficiary->reserved)) return BANK_WALLET_REJECT_BAD_FIELD;
    if (length < BANK_IBAN_MIN || length > BANK_IBAN_MAX) return BANK_WALLET_REJECT_BAD_IBAN;
    if (!wallet_model_zero(beneficiary->iban + length, BANK_IBAN_MAX - length)) return BANK_WALLET_REJECT_BAD_IBAN;
    return model_iban_valid(beneficiary->iban, length) ? 0 : BANK_WALLET_REJECT_BAD_IBAN;
}

uint8_t model_name_problem(const bank_wallet_name *name) {
    if (name->field < 1 || name->field > 2 || name->flags > 1 || name->len > BANK_NAME_MAX || name->reserved != 0) {
        return BANK_WALLET_REJECT_BAD_FIELD;
    }
    if (!wallet_model_zero(name->text + name->len, BANK_NAME_MAX - name->len)) return BANK_WALLET_REJECT_BAD_FIELD;
    for (size_t index = 0; index < name->len; index++) {
        if ((unsigned char)name->text[index] < 0x20) return BANK_WALLET_REJECT_BAD_FIELD;
    }
    return 0;
}

uint8_t model_txn_problem(const bank_wallet_txn *txn) {
    if (wallet_model_zero(txn->txn_id, sizeof txn->txn_id) || txn->text_len > BANK_TXN_TEXT_MAX) return BANK_WALLET_REJECT_BAD_FIELD;
    if (!wallet_model_zero(txn->text + txn->text_len, BANK_TXN_TEXT_MAX - txn->text_len)) return BANK_WALLET_REJECT_BAD_FIELD;
    if (!amount_ok(txn->amount_cents) || !amount_ok(txn->balance_after_cents)) return BANK_WALLET_REJECT_BAD_AMOUNT;
    return txn->created_utc < 1 ? BANK_WALLET_REJECT_BAD_TIME : 0;
}

bool model_find_wallet(const wallet_book *book, uint64_t wallet, uint32_t *place) {
    uint32_t used = model_used(book->n_wallets, WALLET_WALLETS_CAP);
    uint32_t index = 0;
    while (index < used && book->wallets[index].wallet < wallet) index++;
    *place = index;
    return index < used && book->wallets[index].wallet == wallet;
}

bool model_find_payee(const wallet_book *book, const uint8_t *account, uint32_t *place) {
    uint32_t low = 0;
    uint32_t high = model_used(book->n_payees, WALLET_PAYEES_CAP);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        int order = memcmp(book->payees[middle].account, account, BANK_ID_BYTES);
        if (order == 0) {
            *place = middle;
            return true;
        }
        if (order < 0) low = middle + 1u;
        else high = middle;
    }
    *place = low;
    return false;
}

bool model_find_txn(const wallet_book *book, const uint8_t *txn_id, uint32_t *place) {
    uint32_t used = model_used(book->n_txns, WALLET_TXNS_CAP);
    for (uint32_t index = 0; index < used; index++) {
        if (memcmp(book->txns[index].txn_id, txn_id, BANK_ID_BYTES) == 0) {
            *place = index;
            return true;
        }
    }
    return false;
}
