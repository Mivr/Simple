#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/convert/books/src/books_convert_internal.h"

enum { EIK_SHORT = 9, EIK_LONG = 13, BIC_SHORT = 8, BIC_LONG = 11, BIC_BANK_LETTERS = 4, IBAN_MIN = 15, IBAN_HEAD = 4 };

enum { COUNTRY_LETTERS = 2 };

static bool code_digit(char letter) {
    return letter >= '0' && letter <= '9';
}

static bool code_upper(char letter) {
    return letter >= 'A' && letter <= 'Z';
}

static bool upper_or_digit(const char *text, uint32_t from, uint32_t length) {
    for (uint32_t place = from; place < length; place++) {
        if (!code_upper(text[place]) && !code_digit(text[place])) return false;
    }
    return true;
}

static bool upper_letters(const char *text, uint32_t count) {
    for (uint32_t place = 0; place < count; place++) {
        if (!code_upper(text[place])) return false;
    }
    return true;
}

static bool all_digits(const char *text, uint32_t length) {
    for (uint32_t place = 0; place < length; place++) {
        if (!code_digit(text[place])) return false;
    }
    return true;
}

static bool eik_shape(const char *text, uint32_t length) {
    return (length == EIK_SHORT || length == EIK_LONG) && all_digits(text, length);
}

static bool bic_shape(const char *text, uint32_t length) {
    if (length != BIC_SHORT && length != BIC_LONG) return false;
    return upper_letters(text, BIC_BANK_LETTERS) && upper_or_digit(text, BIC_BANK_LETTERS, length);
}

static bool iban_shape(const char *text, uint32_t length) {
    if (length < IBAN_MIN || length > OLD_INVOICES_IBAN_MAX) return false;
    if (!upper_letters(text, COUNTRY_LETTERS) || !all_digits(text + COUNTRY_LETTERS, IBAN_HEAD - COUNTRY_LETTERS)) return false;
    return upper_or_digit(text, IBAN_HEAD, length);
}

bool books_convert_code_ok(uint8_t field, const char *text, uint32_t length) {
    if (field == OLD_INVOICES_FIELD_EIK) return eik_shape(text, length);
    if (field == OLD_INVOICES_FIELD_BIC) return bic_shape(text, length);
    return field == OLD_INVOICES_FIELD_IBAN && iban_shape(text, length);
}
