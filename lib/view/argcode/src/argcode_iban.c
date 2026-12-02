#include "lib/view/argcode/src/argcode_internal.h"

enum { IBAN_HEAD = 4, IBAN_COUNTRY = 2, IBAN_MODULUS = 97, IBAN_REMAINDER = 1, DECIMAL = 10, LETTER_VALUE_BASE = 10 };

static uint32_t remainder_with(uint32_t remainder, char symbol) {
    if (argcode_digit(symbol)) return (remainder * DECIMAL + (uint32_t)(symbol - '0')) % IBAN_MODULUS;
    return (remainder * DECIMAL * DECIMAL + (uint32_t)(symbol - 'A') + LETTER_VALUE_BASE) % IBAN_MODULUS;
}

static bool iban_layout(core_str_t text) {
    if (text.ptr == NULL || text.len < ARGCODE_IBAN_MIN || text.len > ARGCODE_IBAN_MAX) return false;
    if (!argcode_capitals(text, 0, IBAN_COUNTRY) || !argcode_digits(text, IBAN_COUNTRY, IBAN_HEAD)) return false;
    return argcode_capitals_or_digits(text, IBAN_HEAD);
}

bool argcode_iban_valid(core_str_t text) {
    uint32_t remainder = 0;
    if (!iban_layout(text)) return false;
    for (size_t index = 0; index < text.len; index++) {
        remainder = remainder_with(remainder, text.ptr[(index + IBAN_HEAD) % text.len]);
    }
    return remainder == IBAN_REMAINDER;
}

static bool length_within(size_t length, const args_field *field) {
    if (field->high < 0 || (uint64_t)length > (uint64_t)field->high) return false;
    return field->low <= 0 || (uint64_t)length >= (uint64_t)field->low;
}

args_rc argcode_iban_checked(args_reader *reader, const args_field *field, core_str_t *value) {
    core_str_t text = {NULL, 0};
    argcode_compacted code = {{0}, 0};
    args_rc presence = argcode_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!argcode_compact(text, &code) || !argcode_iban_valid((core_str_t){code.bytes, code.length})) {
        return argcode_refuse(reader, field);
    }
    return argcode_keep(reader, text, &code, value);
}

args_rc argcode_iban_shape(args_reader *reader, const args_field *field, core_str_t *value) {
    return argcode_invoice_code(reader, field, value, iban_layout);
}

args_rc argcode_compact_account(args_reader *reader, const args_field *field, core_str_t *value) {
    core_str_t text = {NULL, 0};
    argcode_compacted code = {{0}, 0};
    args_rc presence = argcode_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!argcode_compact_strict(text, &code) || !length_within(code.length, field)) {
        return argcode_refuse(reader, field);
    }
    return argcode_keep(reader, text, &code, value);
}
