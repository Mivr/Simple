#include "systems/club/books/bankbook/src/bankbook_internal.h"

enum { ASCII_SPACE = 0x20, ASCII_DELETE = 0x7F, ALL_LINE_FLAGS = 7 };

static bool lower_letter(char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static bool upper_or_digit(char byte) {
    return (byte >= 'A' && byte <= 'Z') || digit(byte);
}

static bool label_ok(const bankbook_account_t *account) {
    size_t position;
    if (account->label_len == 0 || account->label_len > BANKBOOK_LABEL_MAX) return false;
    if (!lower_letter(account->label[0])) return false;
    for (position = 1; position < account->label_len; position++) {
        char byte = account->label[position];
        if (!lower_letter(byte) && !digit(byte) && byte != '-') return false;
    }
    return bankbook_all_zero(account->label + account->label_len, BANKBOOK_LABEL_MAX - account->label_len);
}

static bool iban_ok(const bankbook_account_t *account) {
    size_t position;
    if (account->iban_len != 0 && (account->iban_len < BANKBOOK_IBAN_MIN || account->iban_len > BANKBOOK_IBAN_MAX)) {
        return false;
    }
    for (position = 0; position < account->iban_len; position++) {
        if (!upper_or_digit(account->iban[position])) return false;
    }
    return bankbook_all_zero(account->iban + account->iban_len, BANKBOOK_IBAN_MAX - account->iban_len);
}

static bool account_fields_ok(const bankbook_account_t *account) {
    if (account->kind < BANKBOOK_ACCOUNT_BANK || account->kind > BANKBOOK_ACCOUNT_OTHER) return false;
    if (account->currency == 0 || account->currency > BANKBOOK_CURRENCY_MAX) return false;
    if (account->reserved != 0 || !bankbook_all_zero(account->reserved2, sizeof account->reserved2)) return false;
    return label_ok(account) && iban_ok(account);
}

uint8_t bankbook_account_problem(const bankbook_account_t *account) {
    if (!account_fields_ok(account)) return BANKBOOK_REJECT_BAD_FIELD;
    if (!bankbook_day_ok(account->opened_day)) return BANKBOOK_REJECT_BAD_DATE;
    if (account->closed_day == 0) return BANKBOOK_VALID;
    if (!bankbook_day_ok(account->closed_day) || account->closed_day < account->opened_day) {
        return BANKBOOK_REJECT_BAD_DATE;
    }
    return BANKBOOK_VALID;
}

uint8_t bankbook_statement_problem(const bankbook_statement_t *statement) {
    if (statement->account == 0) return BANKBOOK_REJECT_BAD_FIELD;
    if (statement->source < BANKBOOK_SOURCE_FILE || statement->source > BANKBOOK_SOURCE_API) {
        return BANKBOOK_REJECT_BAD_FIELD;
    }
    if (statement->void_reason != 0 || !bankbook_all_zero(statement->reserved, sizeof statement->reserved)) {
        return BANKBOOK_REJECT_BAD_FIELD;
    }
    return BANKBOOK_VALID;
}

static bool line_shape_ok(const bankbook_line_t *line) {
    if (line->line != 0 || line->kind >= BANKBOOK_KINDS || ((unsigned)line->flags & ~(unsigned)ALL_LINE_FLAGS) != 0u) {
        return false;
    }
    if (line->rows == 0 || (line->rows > 1 && (line->flags & BANKBOOK_LINE_AGGREGATE) == 0)) return false;
    return line->seq != 0;
}

static bool line_lengths_ok(const bankbook_line_t *line) {
    return line->name_len <= BANKBOOK_NAME_MAX && line->reference_len <= BANKBOOK_REFERENCE_MAX &&
           line->party_account_len <= BANKBOOK_PARTY_ACCOUNT_MAX;
}

uint8_t bankbook_line_problem(const bankbook_line_t *line) {
    if (!line_shape_ok(line) || !line_lengths_ok(line)) return BANKBOOK_REJECT_BAD_FIELD;
    if (bankbook_all_zero(line->bank_ref, sizeof line->bank_ref)) return BANKBOOK_REJECT_BAD_FIELD;
    if (line->void_reason != 0 || !bankbook_all_zero(line->reserved, sizeof line->reserved)) {
        return BANKBOOK_REJECT_BAD_FIELD;
    }
    return BANKBOOK_VALID;
}

uint8_t bankbook_void_problem(const bankbook_void_t *decision) {
    if (decision->what != BANKBOOK_VOID_LINE && decision->what != BANKBOOK_VOID_STATEMENT) {
        return BANKBOOK_REJECT_BAD_FIELD;
    }
    if (decision->reason < BANKBOOK_VOID_DUPLICATE || decision->reason > BANKBOOK_VOID_OTHER) {
        return BANKBOOK_REJECT_BAD_FIELD;
    }
    if (decision->person == 0 || decision->decided_utc <= 0) return BANKBOOK_REJECT_BAD_FIELD;
    if (decision->reserved != 0 || decision->reserved2 != 0) return BANKBOOK_REJECT_BAD_FIELD;
    return BANKBOOK_VALID;
}

static bool no_control_byte(const char *text, size_t length) {
    size_t position;
    for (position = 0; position < length; position++) {
        unsigned char byte = (unsigned char)text[position];
        if (byte < ASCII_SPACE || byte == ASCII_DELETE) return false;
    }
    return true;
}

static bool party_account_ok(const textparts_part_t *part) {
    size_t position;
    if (part->part != 0 || part->n_parts != 1) return false;
    for (position = 0; position < part->len; position++) {
        if (!upper_or_digit(part->text[position])) return false;
    }
    return true;
}

bool bankbook_part_fields_ok(const textparts_part_t *part) {
    if (!textparts_part_ok(part)) return false;
    if (part->field < BANKBOOK_TEXT_NAME || part->field > BANKBOOK_TEXT_PARTY_ACCOUNT) return false;
    if (!no_control_byte(part->text, part->len)) return false;
    return part->field != BANKBOOK_TEXT_PARTY_ACCOUNT || party_account_ok(part);
}
