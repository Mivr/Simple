#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/money/books/bankbook/src/bankbook_part.h"

enum { BANKBOOK_SPACE = 0x20, BANKBOOK_DELETE = 0x7F };

static bool bankbook_lower_letter(char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool bankbook_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static bool bankbook_upper_or_digit(char byte) {
    return (byte >= 'A' && byte <= 'Z') || bankbook_digit(byte);
}

static bool bankbook_label_ok(const books_bankbook_account_set *account) {
    if (account->label_len == 0u || account->label_len > BOOKS_LABEL_MAX) return false;
    if (!bankbook_lower_letter(account->label[0])) return false;
    for (uint32_t place = 1; place < account->label_len; place++) {
        char byte = account->label[place];
        if (!bankbook_lower_letter(byte) && !bankbook_digit(byte) && byte != '-') return false;
    }
    return bankbook_all_zero(account->label + account->label_len, BOOKS_LABEL_MAX - account->label_len);
}

static bool bankbook_iban_ok(const books_bankbook_account_set *account) {
    if (account->iban_len > BOOKS_IBAN_MAX) return false;
    if (account->iban_len != 0u && account->iban_len < BANKBOOK_IBAN_MIN) return false;
    for (uint32_t place = 0; place < account->iban_len; place++) {
        if (!bankbook_upper_or_digit(account->iban[place])) return false;
    }
    return bankbook_all_zero(account->iban + account->iban_len, BOOKS_IBAN_MAX - account->iban_len);
}

static bool bankbook_account_fields_ok(const books_bankbook_account_set *account) {
    if (account->kind < BOOKS_ACCOUNT_BANK || account->kind > BOOKS_ACCOUNT_OTHER) return false;
    if (account->currency == 0u || account->currency > BOOKS_CURRENCY_MAX) return false;
    if (account->reserved != 0u || !bankbook_all_zero(account->reserved2, sizeof account->reserved2)) return false;
    return bankbook_label_ok(account) && bankbook_iban_ok(account);
}

uint8_t bankbook_account_problem(const books_bankbook_account_set *account) {
    if (!bankbook_account_fields_ok(account)) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    if (!bankbook_day_ok(account->opened_day)) return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    if (account->closed_day == 0) return BANKBOOK_VALID;
    if (!bankbook_day_ok(account->closed_day) || account->closed_day < account->opened_day) {
        return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    }
    return BANKBOOK_VALID;
}

uint8_t bankbook_statement_problem(const books_bankbook_statement_set *statement) {
    if (statement->account == 0u) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    if (statement->source < BOOKS_STATEMENT_FILE || statement->source > BOOKS_STATEMENT_API) {
        return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    }
    if (statement->void_reason != 0u || !bankbook_all_zero(statement->reserved, sizeof statement->reserved)) {
        return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    }
    return BANKBOOK_VALID;
}

static bool bankbook_line_shape_ok(const books_bankbook_line_set *line) {
    if (line->line != 0u || line->kind >= BANKBOOK_KINDS || line->flags > BOOKS_LINE_FLAGS_ALL) return false;
    if (line->rows == 0u || (line->rows > 1u && (line->flags & BOOKS_LINE_AGGREGATE) == 0u)) return false;
    return line->seq != 0u;
}

static bool bankbook_line_lengths_ok(const books_bankbook_line_set *line) {
    return line->name_len <= BOOKS_NAME_MAX && line->reference_len <= BOOKS_REFERENCE_MAX &&
           line->party_account_len <= BOOKS_PARTY_ACCOUNT_MAX;
}

uint8_t bankbook_line_problem(const books_bankbook_line_set *line) {
    if (!bankbook_line_shape_ok(line) || !bankbook_line_lengths_ok(line)) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    if (bankbook_all_zero(line->bank_ref, sizeof line->bank_ref)) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    if (line->void_reason != 0u || line->text_missing != 0u) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    if (!bankbook_all_zero(line->reserved, sizeof line->reserved)) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    return BANKBOOK_VALID;
}

static bool bankbook_utf8(ev_bytes text) {
    uint32_t place = 0;
    while (place < text.len) {
        size_t length = json_utf8_seq_len(text.bytes + place, text.len - place);
        if (length == 0u) return false;
        place += (uint32_t)length;
    }
    return true;
}

static bool bankbook_bytes_fit(uint8_t field, ev_bytes text) {
    for (uint32_t place = 0; place < text.len; place++) {
        unsigned char byte = text.bytes[place];
        if (byte < BANKBOOK_SPACE || byte == BANKBOOK_DELETE) return false;
        if (field == BOOKS_TEXT_PARTY_ACCOUNT && !bankbook_upper_or_digit((char)byte)) return false;
    }
    return true;
}

uint8_t bankbook_text_problem(uint8_t field, ev_bytes text) {
    if (text.len == 0u) return BANKBOOK_VALID;
    if (!bankbook_utf8(text)) return BANKBOOK_SKIPPED;
    return bankbook_bytes_fit(field, text) ? BANKBOOK_VALID : BOOKS_BANKBOOK_REJECT_BAD_FIELD;
}

static bool bankbook_length_same(const books_bankbook_line_set *held, uint8_t missing, uint8_t left, uint8_t right) {
    return (held->text_missing & missing) != 0u || left == right;
}

static bool bankbook_lengths_same(const books_bankbook_line_set *held, const books_bankbook_line_set *given) {
    return bankbook_length_same(held, BOOKS_MISSING_NAME, held->name_len, given->name_len) &&
           bankbook_length_same(held, BOOKS_MISSING_REFERENCE, held->reference_len, given->reference_len) &&
           bankbook_length_same(held, BOOKS_MISSING_PARTY_ACCOUNT, held->party_account_len, given->party_account_len);
}

bool bankbook_same_content(const books_bankbook_line_set *held, const books_bankbook_line_set *given) {
    return held->kind == given->kind && held->booked_day == given->booked_day &&
           held->value_day == given->value_day && held->amount_cents == given->amount_cents &&
           held->balance_cents == given->balance_cents && held->rows == given->rows && held->flags == given->flags &&
           held->subtype == given->subtype && bankbook_lengths_same(held, given);
}
