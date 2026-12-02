#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/cred/src/cred_scan.h"

enum { ESCAPE_BYTES = 6, FIRST_VISIBLE = 0x21, LAST_VISIBLE = 0x7E };

static unsigned char escaped_symbol(core_str_t text, uint64_t offset, uint64_t *used) {
    unsigned value = 0;
    if (text.len - offset < 2) {
        *used = 1;
        return 0;
    }
    *used = 2;
    if (text.ptr[offset + 1] != 'u') {
        return strchr("\"\\/", text.ptr[offset + 1]) != NULL ? (unsigned char)text.ptr[offset + 1] : 0;
    }
    for (uint64_t index = 2; index < ESCAPE_BYTES && offset + index < text.len; index++) {
        int digit = core_parse_hex_nibble(text.ptr[offset + index]);
        if (digit < 0) {
            return 0;
        }
        value = value * 16 + (unsigned)digit;
        *used = index + 1;
    }
    return *used == ESCAPE_BYTES && value >= FIRST_VISIBLE && value <= LAST_VISIBLE ? (unsigned char)value : 0;
}

unsigned char cred_decoded_symbol(core_str_t text, uint64_t offset, uint64_t *used) {
    if (text.ptr[offset] == '\\') {
        return escaped_symbol(text, offset, used);
    }
    *used = 1;
    return (unsigned char)text.ptr[offset];
}

static bool decimal_symbol(unsigned char symbol) {
    return symbol >= '0' && symbol <= '9';
}

static bool hex_symbol(unsigned char symbol) {
    return decimal_symbol(symbol) || (symbol >= 'a' && symbol <= 'f') || (symbol >= 'A' && symbol <= 'F');
}

static uint16_t minimum_for(bool decimal, bool hex) {
    if (decimal) {
        return CRED_ECHO_DIGITS_MIN;
    }
    return hex ? CRED_ECHO_HEX_MIN : CRED_ECHO_MIN;
}

uint64_t cred_echo_minimum(core_str_t secret) {
    bool decimal = true;
    bool hex = true;
    for (uint64_t index = 0; index < secret.len; index++) {
        decimal = decimal && decimal_symbol((unsigned char)secret.ptr[index]);
        hex = hex && hex_symbol((unsigned char)secret.ptr[index]);
    }
    return minimum_for(decimal, hex);
}

static unsigned char piece_symbol(const cred_piece *piece, uint64_t index) {
    uint64_t used = 0;
    return cred_decoded_symbol(piece->text, piece->offset[index], &used);
}

static uint16_t piece_minimum(const cred_piece *piece) {
    bool decimal = true;
    bool hex = true;
    for (uint64_t index = 0; index < piece->symbols; index++) {
        unsigned char symbol = piece_symbol(piece, index);
        decimal = decimal && decimal_symbol(symbol);
        hex = hex && hex_symbol(symbol);
    }
    return minimum_for(decimal, hex);
}

bool cred_piece_read(cred_piece *piece, core_str_t returned) {
    uint64_t offset = 0;
    memset(piece, 0, sizeof *piece);
    if (returned.len > CRED_PLAIN_TEXT_MAX || (returned.ptr == NULL && returned.len > 0)) {
        return false;
    }
    piece->text = returned;
    while (offset < returned.len) {
        uint64_t used = 0;
        (void)cred_decoded_symbol(returned, offset, &used);
        piece->offset[piece->symbols] = (uint8_t)offset;
        piece->symbols++;
        offset += used;
    }
    piece->minimum = piece_minimum(piece);
    return true;
}

static void piece_borders(const cred_piece *piece, uint8_t *border) {
    uint64_t length = 0;
    border[0] = 0;
    for (uint64_t index = 1; index < piece->symbols; index++) {
        unsigned char symbol = piece_symbol(piece, index);
        while (length > 0 && symbol != piece_symbol(piece, length)) {
            length = border[length - 1];
        }
        length += symbol == piece_symbol(piece, length) ? 1 : 0;
        border[index] = (uint8_t)length;
    }
}

static bool piece_found(const cred_piece *piece, const uint8_t *border, core_str_t secret) {
    uint64_t matched = 0;
    for (uint64_t index = 0; index < secret.len; index++) {
        unsigned char symbol = (unsigned char)secret.ptr[index];
        while (matched > 0 && symbol != piece_symbol(piece, matched)) {
            matched = border[matched - 1];
        }
        matched += symbol == piece_symbol(piece, matched) ? 1 : 0;
        if (matched == piece->symbols) {
            return true;
        }
    }
    return false;
}

bool cred_piece_inside(const cred_piece *piece, core_str_t secret) {
    uint8_t border[CRED_PLAIN_TEXT_MAX];
    bool found = false;
    if (piece->symbols == 0 || piece->symbols < piece->minimum || secret.len < piece->symbols) {
        return false;
    }
    if (secret.len < cred_echo_minimum(secret)) {
        return false;
    }
    piece_borders(piece, border);
    found = piece_found(piece, border, secret);
    cred_wipe(border, sizeof border);
    return found;
}
