#include "lib/base/core/parse.h"
#include "lib/fmt/cred/src/cred_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    QUANTUM_BYTES = 3,
    QUANTUM_SYMBOLS = 4,
    SIXTET = 63,
    SIXTET_BITS = 6,
    FIRST_SIXTET_SHIFT = (QUANTUM_SYMBOLS - 1) * SIXTET_BITS,
    NIBBLE = 15,
    NIBBLE_BITS = 4,
    HEX_DIGITS_PER_BYTE = 2,
    FIRST_PLAIN = 0x20
};

static const char standard_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char url_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static const char upper_digits[] = "0123456789ABCDEF";
static const char lower_digits[] = "0123456789abcdef";

static void put_quantum(const unsigned char *bytes, uint64_t present, bool url, core_buf_t *sink) {
    const char *alphabet = url ? url_alphabet : standard_alphabet;
    uint32_t bits = 0;
    for (uint64_t index = 0; index < QUANTUM_BYTES; index++) {
        bits = bits << CRED_BYTE_BITS | (index < present ? bytes[index] : 0U);
    }
    for (uint64_t index = 0; index < QUANTUM_SYMBOLS; index++) {
        if (index <= present) {
            core_buf_put_char(sink, alphabet[bits >> (FIRST_SIXTET_SHIFT - SIXTET_BITS * index) & SIXTET]);
        } else if (!url) {
            core_buf_put_char(sink, '=');
        }
    }
    cred_wipe(&bits, sizeof bits);
}

void cred_base64(core_str_t input, bool url, core_buf_t *sink) {
    const unsigned char *bytes = (const unsigned char *)input.ptr;
    for (uint64_t offset = 0; offset < input.len; offset += QUANTUM_BYTES) {
        uint64_t left = input.len - offset;
        put_quantum(bytes + offset, left < QUANTUM_BYTES ? left : QUANTUM_BYTES, url, sink);
    }
}

void cred_hex_upper(core_str_t input, core_buf_t *sink) {
    const unsigned char *bytes = (const unsigned char *)input.ptr;
    unsigned char value = 0;
    for (uint64_t offset = 0; offset < input.len; offset++) {
        value = bytes[offset];
        core_buf_put_char(sink, upper_digits[value >> NIBBLE_BITS]);
        core_buf_put_char(sink, upper_digits[value & NIBBLE]);
    }
    cred_wipe(&value, sizeof value);
}

static bool decode_pair(unsigned char *bytes, uint64_t index) {
    int nibbles[HEX_DIGITS_PER_BYTE] = {core_parse_hex_nibble((char)bytes[HEX_DIGITS_PER_BYTE * index]),
                                        core_parse_hex_nibble((char)bytes[HEX_DIGITS_PER_BYTE * index + 1])};
    bool digits = nibbles[0] >= 0 && nibbles[1] >= 0;
    if (digits) {
        bytes[index] = (unsigned char)((unsigned)nibbles[0] << NIBBLE_BITS | (unsigned)nibbles[1]);
    }
    cred_wipe(nibbles, sizeof nibbles);
    return digits;
}

bool cred_hex_decode(unsigned char *bytes, uint64_t length, uint64_t *decoded) {
    if (length % HEX_DIGITS_PER_BYTE != 0) {
        return false;
    }
    for (uint64_t index = 0; index < length / HEX_DIGITS_PER_BYTE; index++) {
        if (!decode_pair(bytes, index)) {
            return false;
        }
    }
    *decoded = length / HEX_DIGITS_PER_BYTE;
    return true;
}

static void put_escaped(unsigned char symbol, core_buf_t *sink) {
    if (symbol == '"' || symbol == '\\') {
        core_buf_put_char(sink, '\\');
        core_buf_put_char(sink, (char)symbol);
    } else if (symbol >= FIRST_PLAIN) {
        core_buf_put_char(sink, (char)symbol);
    } else {
        core_buf_put_char(sink, '\\');
        core_buf_put_char(sink, 'u');
        core_buf_put_char(sink, '0');
        core_buf_put_char(sink, '0');
        core_buf_put_char(sink, lower_digits[symbol >> NIBBLE_BITS]);
        core_buf_put_char(sink, lower_digits[symbol & NIBBLE]);
    }
    cred_wipe(&symbol, sizeof symbol);
}

bool cred_json_string(core_str_t input, core_buf_t *sink) {
    const unsigned char *bytes = (const unsigned char *)input.ptr;
    uint64_t offset = 0;
    core_buf_put_char(sink, '"');
    while (offset < input.len) {
        uint64_t length = json_utf8_seq_len(bytes + offset, input.len - offset);
        if (length == 0) {
            return false;
        }
        if (length == 1) {
            put_escaped(bytes[offset], sink);
        } else {
            core_buf_put(sink, bytes + offset, length);
        }
        offset += length;
    }
    core_buf_put_char(sink, '"');
    return true;
}
