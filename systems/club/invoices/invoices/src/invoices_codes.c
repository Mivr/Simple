#include "systems/club/invoices/invoices/src/invoices_internal.h"

enum {
    EIK_SHORT = 9,
    EIK_LONG = 13,
    EIK_MODULUS = 11,
    EIK_RETRY = 10,
    EIK_BRANCH_AT = 8,
    BIC_SHORT = 8,
    BIC_LONG = 11,
    BIC_BANK_LETTERS = 4,
    IBAN_BG_BYTES = 22,
    IBAN_HEAD = 4,
    IBAN_MODULUS = 97,
    IBAN_LETTER_BASE = 10,
    DECIMAL = 10,
    CONTROL_LAST = 0x1F,
    DELETE_BYTE = 0x7F
};

static const int64_t euro_input_max = (INT64_MAX - INVOICES_BGN_PER_EUR_SCALED / 2) / INVOICES_BGN_RATE_SCALE;

static const uint8_t eik_first[8] = {1, 2, 3, 4, 5, 6, 7, 8};
static const uint8_t eik_second[8] = {3, 4, 5, 6, 7, 8, 9, 10};
static const uint8_t branch_first[4] = {2, 7, 3, 5};
static const uint8_t branch_second[4] = {4, 9, 5, 7};

static bool is_digit(char letter) {
    return letter >= '0' && letter <= '9';
}

static bool is_upper(char letter) {
    return letter >= 'A' && letter <= 'Z';
}

static bool upper_or_digit(const char *text, size_t from, size_t len) {
    size_t position;
    for (position = from; position < len; position++) {
        if (!is_upper(text[position]) && !is_digit(text[position])) return false;
    }
    return true;
}

static bool letters(const char *text, size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (!is_upper(text[position])) return false;
    }
    return true;
}

static bool digits(const char *text, size_t len) {
    size_t position;
    for (position = 0; position < len; position++) {
        if (!is_digit(text[position])) return false;
    }
    return true;
}

static unsigned weighted(const char *text, const uint8_t *weights, size_t count) {
    unsigned sum = 0;
    size_t position;
    for (position = 0; position < count; position++) sum += (unsigned)(text[position] - '0') * weights[position];
    return sum % EIK_MODULUS;
}

static bool check_digit_ok(const char *text, const uint8_t *first, const uint8_t *second, size_t count) {
    unsigned check = weighted(text, first, count);
    if (check == EIK_RETRY) check = weighted(text, second, count) % EIK_RETRY;
    return check == (unsigned)(text[count] - '0');
}

bool invoices_eik_valid(core_str_t eik) {
    if (eik.ptr == NULL || (eik.len != EIK_SHORT && eik.len != EIK_LONG) || !digits(eik.ptr, eik.len)) return false;
    if (!check_digit_ok(eik.ptr, eik_first, eik_second, sizeof eik_first)) return false;
    if (eik.len == EIK_SHORT) return true;
    return check_digit_ok(eik.ptr + EIK_BRANCH_AT, branch_first, branch_second, sizeof branch_first);
}

static bool iban_shape(const char *text, size_t len) {
    if (len < INVOICES_IBAN_MIN || len > INVOICES_IBAN_MAX) return false;
    return letters(text, 2) && is_digit(text[2]) && is_digit(text[3]) && upper_or_digit(text, IBAN_HEAD, len);
}

static unsigned iban_fold(unsigned remainder, char letter) {
    if (is_digit(letter)) return (remainder * DECIMAL + (unsigned)(letter - '0')) % IBAN_MODULUS;
    remainder = (remainder * DECIMAL * DECIMAL + (unsigned)(letter - 'A') + IBAN_LETTER_BASE);
    return remainder % IBAN_MODULUS;
}

bool invoices_iban_valid(core_str_t iban) {
    unsigned remainder = 0;
    size_t position;
    if (iban.ptr == NULL || !iban_shape(iban.ptr, iban.len)) return false;
    if (iban.ptr[0] == 'B' && iban.ptr[1] == 'G' && iban.len != IBAN_BG_BYTES) return false;
    for (position = 0; position < iban.len; position++) {
        remainder = iban_fold(remainder, iban.ptr[(position + IBAN_HEAD) % iban.len]);
    }
    return remainder == 1;
}

bool invoices_to_euro(int64_t cents, uint16_t currency, int64_t *euro_cents) {
    int64_t magnitude;
    if (euro_cents == NULL) return false;
    *euro_cents = 0;
    if (currency == INVOICES_CURRENCY_EUR) {
        *euro_cents = cents;
        return true;
    }
    if (currency != INVOICES_CURRENCY_BGN || cents > euro_input_max || cents < -euro_input_max) return false;
    magnitude = cents < 0 ? -cents : cents;
    magnitude = (magnitude * INVOICES_BGN_RATE_SCALE + INVOICES_BGN_PER_EUR_SCALED / 2) / INVOICES_BGN_PER_EUR_SCALED;
    *euro_cents = cents < 0 ? -magnitude : magnitude;
    return true;
}

bool invoices_printable(const char *text, size_t len) {
    size_t position;
    for (position = 0; position < len; position++) {
        unsigned char byte = (unsigned char)text[position];
        if (byte <= CONTROL_LAST || byte == DELETE_BYTE) return false;
    }
    return true;
}

static bool vat_number_shape(const char *text, size_t len) {
    if (len < INVOICES_VAT_NO_MIN || len > INVOICES_VAT_NO_MAX) return false;
    return letters(text, 2) && upper_or_digit(text, 2, len);
}

static bool bic_shape(const char *text, size_t len) {
    if (len != BIC_SHORT && len != BIC_LONG) return false;
    return letters(text, BIC_BANK_LETTERS) && upper_or_digit(text, BIC_BANK_LETTERS, len);
}

bool invoices_code_format_ok(uint8_t field, const char *text, size_t len) {
    switch (field) {
    case INVOICES_FIELD_EIK: return (len == EIK_SHORT || len == EIK_LONG) && digits(text, len);
    case INVOICES_FIELD_VAT_NO: return vat_number_shape(text, len);
    case INVOICES_FIELD_IBAN: return iban_shape(text, len);
    case INVOICES_FIELD_BIC: return bic_shape(text, len);
    default: return false;
    }
}

bool invoices_drive_id_ok(const char *text, size_t len) {
    size_t position;
    for (position = 0; position < len; position++) {
        char letter = text[position];
        bool lower_letter = letter >= 'a' && letter <= 'z';
        if (!is_upper(letter) && !lower_letter && !is_digit(letter) && letter != '-' && letter != '_') return false;
    }
    return true;
}
