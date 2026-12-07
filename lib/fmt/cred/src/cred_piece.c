#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/cred/src/cred_scan.h"

enum { ESCAPE_BYTES = 6, FIRST_VISIBLE = 0x21, LAST_VISIBLE = 0x7E };

static unsigned char escaped_symbol(core_str_t text, uint64_t offset, uint64_t *used) {
    unsigned value = 0;
    if (text.len - offset < CRED_SHORT_ESCAPE_BYTES) {
        *used = 1;
        return 0;
    }
    *used = CRED_SHORT_ESCAPE_BYTES;
    if (text.ptr[offset + 1] != 'u') {
        return strchr("\"\\/", text.ptr[offset + 1]) != NULL ? (unsigned char)text.ptr[offset + 1] : 0;
    }
    for (uint64_t index = CRED_ESCAPE_DIGITS_FROM; index < ESCAPE_BYTES && offset + index < text.len; index++) {
        int digit = core_parse_hex_nibble(text.ptr[offset + index]);
        if (digit < 0) {
            return 0;
        }
        value = value * CRED_HEX_BASE + (unsigned)digit;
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

uint64_t cred_echo_minimum(core_str_t secret) {
    bool decimal = true;
    bool hex = true;
    for (uint64_t index = 0; index < secret.len; index++) {
        decimal = decimal && decimal_symbol((unsigned char)secret.ptr[index]);
        hex = hex && hex_symbol((unsigned char)secret.ptr[index]);
    }
    if (decimal) {
        return CRED_ECHO_DIGITS_MIN;
    }
    return hex ? CRED_ECHO_HEX_MIN : CRED_ECHO_MIN;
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
    return true;
}

static unsigned char piece_symbol(const cred_piece *piece, uint64_t index) {
    uint64_t used = 0;
    return cred_decoded_symbol(piece->text, piece->offset[index], &used);
}

static bool run_reaches_minimum(cred_run *run, unsigned char symbol) {
    run->bytes++;
    run->digits = decimal_symbol(symbol) ? run->digits + 1 : 0;
    run->hexes = hex_symbol(symbol) ? run->hexes + 1 : 0;
    if (run->bytes >= CRED_ECHO_MIN && run->hexes < CRED_ECHO_MIN) {
        return true;
    }
    if (run->bytes >= CRED_ECHO_HEX_MIN && run->digits < CRED_ECHO_HEX_MIN) {
        return true;
    }
    return run->bytes >= CRED_ECHO_DIGITS_MIN;
}

static bool diagonal_shares(const cred_piece *piece, core_str_t secret, uint64_t text_at, uint64_t secret_at) {
    cred_run run = {0, 0, 0};
    for (; text_at < piece->symbols && secret_at < secret.len; text_at++, secret_at++) {
        unsigned char symbol = (unsigned char)secret.ptr[secret_at];
        if (piece_symbol(piece, text_at) != symbol) {
            run = (cred_run){0, 0, 0};
        } else if (run_reaches_minimum(&run, symbol)) {
            return true;
        }
    }
    return false;
}

bool cred_piece_shares(const cred_piece *piece, core_str_t secret) {
    if (secret.len < cred_echo_minimum(secret)) {
        return false;
    }
    for (uint64_t start = 0; start < secret.len; start++) {
        if (diagonal_shares(piece, secret, 0, start)) {
            return true;
        }
    }
    for (uint64_t start = 1; start < piece->symbols; start++) {
        if (diagonal_shares(piece, secret, start, 0)) {
            return true;
        }
    }
    return false;
}

static bool decoded_equal(core_str_t text, core_str_t secret) {
    uint64_t offset = 0;
    uint64_t matched = 0;
    while (matched < secret.len && offset < text.len) {
        uint64_t used = 0;
        if (cred_decoded_symbol(text, offset, &used) != (unsigned char)secret.ptr[matched]) {
            return false;
        }
        offset += used;
        matched++;
    }
    return matched == secret.len && offset == text.len;
}

bool cred_piece_holds(const cred_piece *piece, core_str_t full, core_str_t secret) {
    return decoded_equal(full, secret) || decoded_equal(piece->text, secret) || cred_piece_shares(piece, secret);
}

bool cred_text_shares(core_str_t text, core_str_t secret) {
    cred_piece piece;
    bool shares = true;
    if (secret.len > CRED_VALUE_MAX || (secret.ptr == NULL && secret.len > 0)) {
        return true;
    }
    if (cred_piece_read(&piece, text)) {
        shares = secret.len > 0 && cred_piece_holds(&piece, text, secret);
    }
    cred_wipe(&piece, sizeof piece);
    return shares;
}
