#include "lib/view/argtext/src/argtext_internal.h"

static bool wallet_decimal(core_str_t text) {
    if (text.len > ARGTEXT_WALLET_DECIMAL_MAX || text.ptr[0] == '0') return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!argtext_digit(text.ptr[index])) return false;
    }
    return true;
}

bool argtext_wallet_id_valid(core_str_t text) {
    uint8_t bytes[ARGTEXT_UUID_BYTES];
    if (text.ptr == NULL || text.len == 0) return false;
    if (text.len == ARGTEXT_UUID_TEXT) return argtext_uuid_parse(text, bytes);
    if (text.len == ARGTEXT_WALLET_HEX_TEXT) return argtext_hex_parse(text, bytes);
    return wallet_decimal(text);
}

static bool bank_ref_shape(core_str_t text) {
    return text.len >= 1 && text.len <= ARGTEXT_BANK_REF_MAX && argtext_printable_bytes(text);
}

args_rc argtext_wallet_id(args_reader *reader, const args_field *field, core_str_t *value) {
    return argtext_shaped(reader, field, value, argtext_wallet_id_valid);
}

args_rc argtext_bank_ref(args_reader *reader, const args_field *field, core_str_t *value) {
    return argtext_shaped(reader, field, value, bank_ref_shape);
}
