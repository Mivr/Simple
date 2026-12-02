#include "lib/view/argcode/src/argcode_internal.h"

enum { CURRENCY_CODES = 13 };

static const char *const currency_codes[CURRENCY_CODES] = {"EUR", "BGN", "USD", "GBP", "CHF", "RON", "PLN",
                                                           "CZK", "HUF", "SEK", "DKK", "NOK", "TRY"};

static bool lower_letter(char symbol) {
    return symbol >= 'a' && symbol <= 'z';
}

static bool label_symbol(char symbol) {
    return lower_letter(symbol) || argcode_digit(symbol) || symbol == '-';
}

static bool label_shape(core_str_t text, size_t most) {
    if (text.len == 0 || text.len > most || !lower_letter(text.ptr[0])) return false;
    for (size_t index = 1; index < text.len; index++) {
        if (!label_symbol(text.ptr[index])) return false;
    }
    return true;
}

static bool account_label_shape(core_str_t text) {
    return label_shape(text, ARGCODE_ACCOUNT_LABEL_MAX);
}

static bool device_label_shape(core_str_t text) {
    return label_shape(text, ARGCODE_DEVICE_LABEL_MAX);
}

static bool currency_shape(core_str_t text) {
    for (size_t index = 0; index < CURRENCY_CODES; index++) {
        if (core_str_eq(text, core_str_from_cstr(currency_codes[index]))) return true;
    }
    return false;
}

args_rc argcode_account_label(args_reader *reader, const args_field *field, core_str_t *value) {
    return argcode_shaped(reader, field, value, account_label_shape);
}

args_rc argcode_device_label(args_reader *reader, const args_field *field, core_str_t *value) {
    return argcode_shaped(reader, field, value, device_label_shape);
}

args_rc argcode_currency(args_reader *reader, const args_field *field, core_str_t *value) {
    return argcode_shaped(reader, field, value, currency_shape);
}
