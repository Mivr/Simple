#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/money/invoices/invoices/src/invoices_glue.h"

enum {
    INVOICES_FIRST_PRINTABLE = 0x20,
    INVOICES_DELETE = 0x7F,
    INVOICES_EIK_SHORT = 9,
    INVOICES_BIC_SHORT = 8,
    INVOICES_BIC_LETTERS = 4,
    INVOICES_IBAN_HEAD = 4,
    INVOICES_COUNTRY_LETTERS = 2
};

static bool invoices_digit(char letter) {
    return letter >= '0' && letter <= '9';
}

static bool invoices_upper(char letter) {
    return letter >= 'A' && letter <= 'Z';
}

static bool invoices_letters(const char *text, size_t from, size_t length) {
    for (size_t place = from; place < length; place++) {
        if (!invoices_upper(text[place])) return false;
    }
    return true;
}

static bool invoices_digits(const char *text, size_t from, size_t length) {
    for (size_t place = from; place < length; place++) {
        if (!invoices_digit(text[place])) return false;
    }
    return true;
}

static bool invoices_upper_or_digit(const char *text, size_t from, size_t length) {
    for (size_t place = from; place < length; place++) {
        if (!invoices_upper(text[place]) && !invoices_digit(text[place])) return false;
    }
    return true;
}

static bool invoices_utf8(ev_bytes text) {
    uint32_t place = 0;
    while (place < text.len) {
        size_t length = json_utf8_seq_len(text.bytes + place, text.len - place);
        if (length == 0) return false;
        place += (uint32_t)length;
    }
    return true;
}

bool invoices_text_ok(ev_bytes text) {
    for (uint32_t place = 0; place < text.len; place++) {
        if (text.bytes[place] < INVOICES_FIRST_PRINTABLE || text.bytes[place] == INVOICES_DELETE) return false;
    }
    return invoices_utf8(text);
}

bool invoices_drive_id_ok(ev_bytes text) {
    for (uint32_t place = 0; place < text.len; place++) {
        char letter = (char)text.bytes[place];
        bool lower = letter >= 'a' && letter <= 'z';
        if (!invoices_upper(letter) && !lower && !invoices_digit(letter) && letter != '-' && letter != '_') return false;
    }
    return true;
}

bool invoices_vat_no_ok(ev_bytes text) {
    const char *letters = (const char *)text.bytes;
    if (text.len == 0u) return true;
    if (text.len < INVOICES_HANDLED_VAT_NO_MIN || text.len > INVOICES_VAT_NO_MAX) return false;
    return invoices_letters(letters, 0, INVOICES_COUNTRY_LETTERS) && invoices_upper_or_digit(letters, INVOICES_COUNTRY_LETTERS, text.len);
}

static bool invoices_iban_shape(const char *text, uint8_t length) {
    if (length < MONEY_INVOICES_IBAN_MIN || length > INVOICES_IBAN_MAX) return false;
    if (!invoices_letters(text, 0, INVOICES_COUNTRY_LETTERS)) return false;
    return invoices_digits(text, INVOICES_COUNTRY_LETTERS, INVOICES_IBAN_HEAD) &&
           invoices_upper_or_digit(text, INVOICES_IBAN_HEAD, length);
}

bool invoices_code_ok(uint8_t field, const char *text, uint8_t length) {
    if (length == 0u) return true;
    switch (field) {
    case INVOICES_FIELD_EIK:
        return (length == INVOICES_EIK_SHORT || length == INVOICES_EIK_MAX) && invoices_digits(text, 0, length);
    case INVOICES_FIELD_BIC:
        if (length != INVOICES_BIC_SHORT && length != INVOICES_BIC_MAX) return false;
        return invoices_letters(text, 0, INVOICES_BIC_LETTERS) && invoices_upper_or_digit(text, INVOICES_BIC_LETTERS, length);
    case INVOICES_FIELD_IBAN: return invoices_iban_shape(text, length);
    default: return false;
    }
}
