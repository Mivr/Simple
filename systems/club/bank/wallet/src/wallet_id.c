#include <string.h>

#include "systems/club/bank/wallet/src/wallet_internal.h"

enum {
    IBAN_HEAD = 4,
    IBAN_MODULUS = 97,
    IBAN_REMAINDER = 1,
    LETTER_VALUE_BASE = 10,
    UUID_TEXT = 36,
    HEX_TEXT = 32,
    DECIMAL_MAX_DIGITS = 19,
    NUMBER_BYTES = 8,
    NOT_HEX = 16
};

static bool is_upper(char symbol) { return symbol >= 'A' && symbol <= 'Z'; }

static bool is_digit(char symbol) { return symbol >= '0' && symbol <= '9'; }

static bool iban_shape_ok(core_str_t iban) {
    size_t index;
    if (!is_upper(iban.ptr[0]) || !is_upper(iban.ptr[1])) return false;
    if (!is_digit(iban.ptr[2]) || !is_digit(iban.ptr[3])) return false;
    for (index = IBAN_HEAD; index < iban.len; index++) {
        if (!is_upper(iban.ptr[index]) && !is_digit(iban.ptr[index])) return false;
    }
    return true;
}

static uint32_t remainder_with(uint32_t remainder, char symbol) {
    uint32_t value;
    if (is_digit(symbol)) return (remainder * 10u + (uint32_t)(symbol - '0')) % IBAN_MODULUS;
    value = (uint32_t)(symbol - 'A') + LETTER_VALUE_BASE;
    return (remainder * 100u + value) % IBAN_MODULUS;
}

bool wallet_iban_ok(core_str_t iban) {
    uint32_t remainder = 0;
    size_t index;
    if (iban.ptr == NULL || iban.len < WALLET_IBAN_MIN || iban.len > WALLET_IBAN_MAX) return false;
    if (!iban_shape_ok(iban)) return false;
    for (index = 0; index < iban.len; index++) {
        remainder = remainder_with(remainder, iban.ptr[(index + IBAN_HEAD) % iban.len]);
    }
    return remainder == IBAN_REMAINDER;
}

static uint8_t hex_value(char symbol) {
    if (is_digit(symbol)) return (uint8_t)(symbol - '0');
    if (symbol >= 'a' && symbol <= 'f') return (uint8_t)(symbol - 'a' + 10);
    if (symbol >= 'A' && symbol <= 'F') return (uint8_t)(symbol - 'A' + 10);
    return NOT_HEX;
}

static bool id_from_hex(const char *text, uint8_t account[CLUB_ID_BYTES]) {
    uint8_t high;
    uint8_t low;
    size_t index;
    for (index = 0; index < CLUB_ID_BYTES; index++) {
        high = hex_value(text[2u * index]);
        low = hex_value(text[2u * index + 1u]);
        if (high == NOT_HEX || low == NOT_HEX) return false;
        account[index] = (uint8_t)((high << 4) | low);
    }
    return true;
}

static bool id_from_decimal(core_str_t text, uint8_t account[CLUB_ID_BYTES]) {
    uint64_t value = 0;
    size_t index;
    if (text.len > DECIMAL_MAX_DIGITS || text.ptr[0] == '0') return false;
    for (index = 0; index < text.len; index++) {
        if (!is_digit(text.ptr[index])) return false;
        value = value * 10u + (uint64_t)(text.ptr[index] - '0');
    }
    memset(account, 0, CLUB_ID_BYTES);
    for (index = 0; index < NUMBER_BYTES; index++) account[index] = (uint8_t)(value >> (8u * index));
    return true;
}

bool wallet_id_from_text(core_str_t text, uint8_t account[CLUB_ID_BYTES]) {
    uint8_t parsed[CLUB_ID_BYTES];
    bool parsed_ok;
    if (text.ptr == NULL || text.len == 0 || account == NULL) return false;
    if (text.len == UUID_TEXT) {
        parsed_ok = club_id_from_uuid_text(parsed, text.ptr, text.len);
    } else if (text.len == HEX_TEXT) {
        parsed_ok = id_from_hex(text.ptr, parsed);
    } else {
        parsed_ok = id_from_decimal(text, parsed);
    }
    if (!parsed_ok) return false;
    memcpy(account, parsed, CLUB_ID_BYTES);
    return true;
}

static size_t decimal_text(const uint8_t account[CLUB_ID_BYTES], char digits[DECIMAL_MAX_DIGITS + 2]) {
    char reversed[DECIMAL_MAX_DIGITS + 2];
    uint64_t value = 0;
    size_t count = 0;
    size_t index;
    for (index = 0; index < NUMBER_BYTES; index++) value |= (uint64_t)account[index] << (8u * index);
    do {
        reversed[count++] = (char)('0' + (int)(value % 10u));
        value /= 10u;
    } while (value != 0);
    for (index = 0; index < count; index++) digits[index] = reversed[count - 1u - index];
    return count;
}

size_t wallet_id_to_text(const uint8_t account[CLUB_ID_BYTES], char *text, size_t cap) {
    char formed[UUID_TEXT + 1];
    size_t len;
    if (account == NULL || text == NULL) return 0;
    if (wallet_bytes_zero(account + NUMBER_BYTES, CLUB_ID_BYTES - NUMBER_BYTES)) {
        len = decimal_text(account, formed);
    } else {
        len = club_id_to_uuid_text(account, formed, sizeof formed);
    }
    if (len == 0 || cap < len) return 0;
    memcpy(text, formed, len);
    if (cap > len) text[len] = '\0';
    return len;
}
