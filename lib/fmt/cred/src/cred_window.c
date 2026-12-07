#include "lib/fmt/cred/src/cred_index.h"
#include "lib/fmt/cred/src/cred_internal.h"

enum {
    MIXED_BYTES = CRED_ECHO_MIN,
    HEX_BYTES = CRED_ECHO_HEX_MIN,
    DIGIT_BYTES = CRED_ECHO_DIGITS_MIN,
    NOT_HEX = -1,
    NIBBLE_BITS = 4,
    DECIMAL_BASE = 10,
    HEX_LETTER_VALUE_FIRST = 10,
    TOP_BYTE_SHIFT = (sizeof(uint64_t) - 1) * CRED_BYTE_BITS
};

static const uint64_t g_hex_tag = 0x8000000000000000u;
static const uint64_t g_decimal_tag = 0x4000000000000000u;
static const uint64_t g_hex_mask = 0xFFFFFFFFFFu;
static const uint64_t g_decimal_span = 1000000000000u;

static unsigned char folded(unsigned char byte) {
    return byte >= 'A' && byte <= 'F' ? (unsigned char)(byte + ('a' - 'A')) : byte;
}

static int nibble_of(unsigned char symbol) {
    if (symbol >= '0' && symbol <= '9') {
        return symbol - '0';
    }
    return symbol >= 'a' && symbol <= 'f' ? symbol - 'a' + HEX_LETTER_VALUE_FIRST : NOT_HEX;
}

static uint8_t counted(uint8_t count) {
    return count < DIGIT_BYTES ? (uint8_t)(count + 1) : count;
}

static void take_nibble(cred_window *window, int nibble) {
    window->hexes = counted(window->hexes);
    window->hex_key = (window->hex_key << NIBBLE_BITS | (uint64_t)nibble) & g_hex_mask;
    if (nibble < DECIMAL_BASE) {
        window->digits = counted(window->digits);
        window->decimal_key = (window->decimal_key * DECIMAL_BASE + (uint64_t)nibble) % g_decimal_span;
        return;
    }
    window->digits = 0;
    window->decimal_key = 0;
}

static void choose(cred_window *window) {
    window->region = CRED_REGION_DIGITS;
    if (window->seen >= MIXED_BYTES && window->hexes < MIXED_BYTES) {
        window->region = CRED_REGION_MIXED;
        window->key = window->mixed_key;
    } else if (window->hexes >= HEX_BYTES && window->digits < HEX_BYTES) {
        window->key = g_hex_tag | window->hex_key;
    } else if (window->digits >= DIGIT_BYTES) {
        window->key = g_decimal_tag | window->decimal_key;
    } else {
        window->region = CRED_REGION_NONE;
        window->key = 0;
    }
}

void cred_window_push(cred_window *window, unsigned char byte) {
    unsigned char symbol = folded(byte);
    int nibble = nibble_of(symbol);
    window->mixed_key = window->mixed_key >> CRED_BYTE_BITS | (uint64_t)symbol << TOP_BYTE_SHIFT;
    window->seen = counted(window->seen);
    if (nibble == NOT_HEX) {
        window->hexes = 0;
        window->digits = 0;
        window->hex_key = 0;
        window->decimal_key = 0;
    } else {
        take_nibble(window, nibble);
    }
    choose(window);
}
