#include "systems/club/invoices/invtool/src/invtool_internal.h"

enum {
    EIK_SHORT = 9,
    EIK_LONG = 13,
    BIC_SHORT = 8,
    BIC_LONG = 11,
    VAT_PREFIX = 2,
    IBAN_COUNTRY = 2,
    IBAN_CHECK_END = 4,
    BIC_PREFIX = 4
};

static bool is_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static bool is_letter(char byte) {
    return byte >= 'A' && byte <= 'Z';
}

static bool letters_then_alnum(core_str_t code, size_t letters, size_t digits_to) {
    size_t position;
    for (position = 0; position < code.len; position++) {
        char byte = code.ptr[position];
        if (position < letters && !is_letter(byte)) return false;
        if (position >= letters && position < digits_to && !is_digit(byte)) return false;
        if (!is_letter(byte) && !is_digit(byte)) return false;
    }
    return true;
}

static bool format_ok(uint8_t field, core_str_t code) {
    switch (field) {
    case INVOICES_FIELD_EIK:
        return (code.len == EIK_SHORT || code.len == EIK_LONG) && letters_then_alnum(code, 0, code.len);
    case INVOICES_FIELD_VAT_NO:
        return code.len >= INVOICES_VAT_NO_MIN && code.len <= INVOICES_VAT_NO_MAX &&
               letters_then_alnum(code, VAT_PREFIX, 0);
    case INVOICES_FIELD_IBAN:
        return code.len >= INVOICES_IBAN_MIN && code.len <= INVOICES_IBAN_MAX &&
               letters_then_alnum(code, IBAN_COUNTRY, IBAN_CHECK_END);
    default: return (code.len == BIC_SHORT || code.len == BIC_LONG) && letters_then_alnum(code, BIC_PREFIX, 0);
    }
}

static char normal_byte(char byte) {
    return byte >= 'a' && byte <= 'z' ? (char)(byte - 'a' + 'A') : byte;
}

static bool normalise(core_str_t given, char *out, size_t *len) {
    size_t position;
    *len = 0;
    for (position = 0; position < given.len; position++) {
        if (given.ptr[position] == ' ') continue;
        if (*len >= INVOICES_IBAN_MAX) return false;
        out[(*len)++] = normal_byte(given.ptr[position]);
    }
    return true;
}

bool invtool_code_parse(const json_value_t *value, uint8_t field, invtool_purpose_t purpose,
                        invtool_values_t *values) {
    char *stored = values->codes[field - INVTOOL_CODE_FIRST];
    core_str_t given, code;
    size_t len = 0;
    if (!json_get_str(value, &given) || !normalise(given, stored, &len)) return false;
    code.ptr = stored;
    code.len = len;
    if (len == 0) code.ptr = NULL;
    if (len == 0 && purpose == INVTOOL_FOR_CORRECTION) {
        values->words[field - 1u] = code;
        return true;
    }
    if (!format_ok(field, code)) return false;
    values->words[field - 1u] = code;
    return true;
}

void invtool_put_code_error(core_buf_t *text, uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_EIK: invtool_put(text, ": give 9 or 13 digits."); break;
    case INVOICES_FIELD_VAT_NO:
        invtool_put(text, ": give 4 to 14 letters and digits starting with two letters, for example BG204123454.");
        break;
    case INVOICES_FIELD_IBAN:
        invtool_put(text, ": give 15 to 34 letters and digits starting with a country code and two digits; spaces "
                          "are removed.");
        break;
    default: invtool_put(text, ": give 8 or 11 letters and digits starting with four letters."); break;
    }
}
