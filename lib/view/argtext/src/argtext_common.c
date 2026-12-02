#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/argtext/src/argtext_internal.h"

enum { HEX_LETTER_BASE = 10, NIBBLE_BITS = 4 };

args_rc argtext_broken(args_reader *reader) {
    args_fail(reader, NULL);
    return ARGS_FAILED;
}

args_rc argtext_text_member(args_reader *reader, const args_field *field, const void *out, core_str_t *text) {
    if (out == NULL) return argtext_broken(reader);
    return args_string(reader, field, text);
}

args_rc argtext_shaped(args_reader *reader, const args_field *field, core_str_t *value, argtext_shape shape) {
    core_str_t text = {NULL, 0};
    args_rc presence = argtext_text_member(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!shape(text)) return argtext_refuse(reader, field);
    *value = text;
    return ARGS_GIVEN;
}

args_rc argtext_refuse(args_reader *reader, const args_field *field) {
    args_fail(reader, field->bad != NULL ? field->bad : field->wrong);
    return ARGS_FAILED;
}

void argtext_put(core_buf_t *text, const char *piece) {
    core_buf_put_str(text, core_str_from_cstr(piece));
}

args_rc argtext_fail_built(args_reader *reader, const core_buf_t *text) {
    if (core_buf_overflow(text)) return argtext_broken(reader);
    args_fail(reader, core_buf_cstr(text));
    return ARGS_FAILED;
}

bool argtext_length_within(size_t length, const args_field *field) {
    if (field->high < 0 || (uint64_t)length > (uint64_t)field->high) return false;
    return field->low <= 0 || (uint64_t)length >= (uint64_t)field->low;
}

bool argtext_control_byte(char byte) {
    unsigned char code = (unsigned char)byte;
    return code < ARGTEXT_FIRST_PRINTABLE || code == ARGTEXT_DELETE;
}

bool argtext_printable_bytes(core_str_t text) {
    size_t position = 0;
    while (position < text.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + position, text.len - position);
        if (length == 0 || argtext_control_byte(text.ptr[position])) return false;
        position += length;
    }
    return true;
}

bool argtext_digit(char symbol) {
    return symbol >= '0' && symbol <= '9';
}

static uint8_t hex_value(char symbol) {
    if (argtext_digit(symbol)) return (uint8_t)(symbol - '0');
    if (symbol >= 'a' && symbol <= 'f') return (uint8_t)(symbol - 'a' + HEX_LETTER_BASE);
    if (symbol >= 'A' && symbol <= 'F') return (uint8_t)(symbol - 'A' + HEX_LETTER_BASE);
    return ARGTEXT_NOT_HEX;
}

bool argtext_hex_pair(const char *pair, uint8_t *byte) {
    uint8_t high = hex_value(pair[0]);
    uint8_t low = hex_value(pair[1]);
    if (high == ARGTEXT_NOT_HEX || low == ARGTEXT_NOT_HEX) return false;
    *byte = (uint8_t)((high << NIBBLE_BITS) | low);
    return true;
}

bool argtext_hex_parse(core_str_t text, uint8_t bytes[ARGTEXT_UUID_BYTES]) {
    uint8_t parsed[ARGTEXT_UUID_BYTES];
    if (text.ptr == NULL || text.len != ARGTEXT_WALLET_HEX_TEXT) return false;
    for (size_t index = 0; index < ARGTEXT_UUID_BYTES; index++) {
        if (!argtext_hex_pair(text.ptr + 2 * index, &parsed[index])) return false;
    }
    for (size_t index = 0; index < ARGTEXT_UUID_BYTES; index++) bytes[index] = parsed[index];
    return true;
}
