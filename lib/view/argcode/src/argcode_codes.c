#include "lib/view/argcode/src/argcode_internal.h"

enum { VAT_COUNTRY = 2, BIC_BANK_LETTERS = 4 };

static bool hex_digit(char symbol) {
    return argcode_digit(symbol) || (symbol >= 'a' && symbol <= 'f') || (symbol >= 'A' && symbol <= 'F');
}

static bool md5_shape(core_str_t text) {
    if (text.len != ARGCODE_MD5_DIGITS) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!hex_digit(text.ptr[index])) return false;
    }
    return true;
}

static bool vat_shape(core_str_t code) {
    if (code.len < ARGCODE_VAT_MIN || code.len > ARGCODE_VAT_MAX) return false;
    return argcode_capitals(code, 0, VAT_COUNTRY) && argcode_capitals_or_digits(code, VAT_COUNTRY);
}

static bool bic_shape(core_str_t code) {
    if (code.len != ARGCODE_BIC_SHORT && code.len != ARGCODE_BIC_LONG) return false;
    return argcode_capitals(code, 0, BIC_BANK_LETTERS) && argcode_capitals_or_digits(code, BIC_BANK_LETTERS);
}

static bool device_upper(core_str_t text, const args_field *field, argcode_compacted *code) {
    code->length = 0;
    if (text.len > ARGCODE_DEVICE_CODE_MAX || (text.len == 0 && field->low > 0)) return false;
    for (size_t index = 0; index < text.len; index++) {
        char symbol = argcode_upper(text.ptr[index]);
        if (!argcode_capital_or_digit(symbol)) return false;
        code->bytes[code->length++] = symbol;
    }
    return true;
}

args_rc argcode_md5(args_reader *reader, const args_field *field, core_str_t *value) {
    return argcode_shaped(reader, field, value, md5_shape);
}

args_rc argcode_vat(args_reader *reader, const args_field *field, core_str_t *value) {
    return argcode_invoice_code(reader, field, value, vat_shape);
}

args_rc argcode_bic(args_reader *reader, const args_field *field, core_str_t *value) {
    return argcode_invoice_code(reader, field, value, bic_shape);
}

args_rc argcode_device_code(args_reader *reader, const args_field *field, core_str_t *value) {
    core_str_t text = {NULL, 0};
    argcode_compacted code = {{0}, 0};
    args_rc presence = argcode_text(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!device_upper(text, field, &code)) return argcode_refuse(reader, field);
    return argcode_keep(reader, text, &code, value);
}
