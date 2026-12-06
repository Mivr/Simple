#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"

enum {
    VALUES_MAX = 3,
    VALUE_ROOM = 112,
    VALUE_MOST = 96,
    TEXT_ROOM = 640,
    TEXT_MOST = 512,
    SLICE_MOST = 40,
    RAW_MARK = 0xC0,
    WIPE_EVERY = 64,
    ALPHABETS = 6,
    TOKENS = 11,
    JUNKS = 10,
    PIECES_MOST = 4,
    OPERATIONS = 8,
    NOT_HEX = -1
};

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t used;
} fuzz_input;

typedef struct fuzz_bytes {
    unsigned char bytes[TEXT_ROOM];
    size_t len;
} fuzz_bytes;

static const char *const g_alphabets[ALPHABETS - 1] = {
    "0123456789", "0123456789abcdef", "0123456789abcdefABCDEF", "abcdefABCDEF0123456789-xyz/\"\\",
    " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~"};
static const char *const g_tokens[TOKENS] = {"\xC3\xA9", "\xF0\x9F\x98\x80", "\xE2\x82\xAC", "a", "B", "0", "7", "\n", "\t", "-", "\x01"};
static const char *const g_junk[JUNKS] = {"\\",          "\\u",      "\\u12G4",    "\\ud83d",    "\\udc00",
                                          "\\ud83d\\u0041", "\\x", "\\\\", "\\u00", "\\uD83D\\uDE00"};

static cred_index g_index;
static fuzz_bytes g_values[VALUES_MAX];
static size_t g_value_count;
static fuzz_bytes g_text;
static fuzz_bytes g_decoded;
static unsigned long g_inputs;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint8_t take(fuzz_input *input) {
    return input->used < input->size ? input->data[input->used++] : 0;
}

static bool exhausted(const fuzz_input *input) {
    return input->used >= input->size;
}

static void put_bytes(fuzz_bytes *into, const char *bytes, size_t length, size_t most) {
    if (into->len + length <= most) {
        memcpy(into->bytes + into->len, bytes, length);
        into->len += length;
    }
}

static void put_symbol(fuzz_bytes *into, size_t alphabet, uint8_t choice, size_t most) {
    if (alphabet == ALPHABETS - 1) {
        put_bytes(into, g_tokens[choice % TOKENS], strlen(g_tokens[choice % TOKENS]), most);
        return;
    }
    put_bytes(into, g_alphabets[alphabet] + choice % strlen(g_alphabets[alphabet]), 1, most);
}

static void build_values(fuzz_input *input, size_t alphabet) {
    g_value_count = (size_t)(take(input) % VALUES_MAX) + 1;
    for (size_t value = 0; value < g_value_count; value++) {
        size_t symbols = take(input) % VALUE_MOST;
        g_values[value].len = 0;
        for (size_t symbol = 0; symbol < symbols; symbol++) {
            put_symbol(&g_values[value], alphabet, take(input), VALUE_MOST);
        }
    }
}

static const unsigned char *slice_of(fuzz_input *input, size_t *length) {
    const fuzz_bytes *value = &g_values[take(input) % g_value_count];
    size_t start = value->len > 0 ? take(input) % value->len : 0;
    size_t wanted = take(input) % SLICE_MOST;
    *length = wanted < value->len - start ? wanted : value->len - start;
    return value->bytes + start;
}

static char hex_digit(unsigned value, bool upper) {
    return (upper ? "0123456789ABCDEF" : "0123456789abcdef")[value & 0x0F];
}

static void put_unit_escape(fuzz_bytes *into, unsigned unit, bool upper) {
    char escape[6] = {'\\', 'u', hex_digit(unit >> 12, upper), hex_digit(unit >> 8, upper), hex_digit(unit >> 4, upper),
                      hex_digit(unit, upper)};
    put_bytes(into, escape, sizeof escape, TEXT_MOST);
}

static void put_escaped_byte(fuzz_bytes *into, unsigned char byte, uint8_t style) {
    const char *shorts = "\"\\/\b\f\n\r\t";
    const char *letters = "\"\\/bfnrt";
    const char *found = byte != 0 ? strchr(shorts, byte) : NULL;
    if ((style & 1) == 0 || byte >= 0x80) {
        put_bytes(into, (const char *)&byte, 1, TEXT_MOST);
    } else if (found != NULL && (style & 2) != 0) {
        char escape[2] = {'\\', letters[found - shorts]};
        put_bytes(into, escape, 2, TEXT_MOST);
    } else {
        put_unit_escape(into, byte, (style & 4) != 0);
    }
}

static size_t lead_length(unsigned char lead) {
    if (lead < 0x80) {
        return 1;
    }
    if (lead < 0xC0 || lead >= 0xF8) {
        return 0;
    }
    return lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : 2;
}

static size_t sequence_length(const unsigned char *bytes, size_t left, uint32_t *point) {
    size_t length = lead_length(bytes[0]);
    uint32_t value;
    if (length == 0 || length > left) {
        return 0;
    }
    value = length == 1 ? bytes[0] : bytes[0] & (0x3Fu >> (length - 1));
    for (size_t index = 1; index < length; index++) {
        if ((bytes[index] & 0xC0) != 0x80) {
            return 0;
        }
        value = value << 6 | (bytes[index] & 0x3Fu);
    }
    *point = value;
    return length;
}

static void put_point_escaped(fuzz_bytes *into, uint32_t point, bool upper) {
    if (point < 0x10000) {
        put_unit_escape(into, point, upper);
        return;
    }
    put_unit_escape(into, 0xD800 + ((point - 0x10000) >> 10), upper);
    put_unit_escape(into, 0xDC00 + ((point - 0x10000) & 0x3FF), upper);
}

static void put_unicode_escaped(fuzz_bytes *into, const unsigned char *bytes, size_t length, bool upper) {
    size_t offset = 0;
    while (offset < length) {
        uint32_t point = 0;
        size_t used = sequence_length(bytes + offset, length - offset, &point);
        bool surrogate = point >= 0xD800 && point <= 0xDFFF;
        if (used == 0 || surrogate || point > 0x10FFFF) {
            put_bytes(into, (const char *)bytes + offset, 1, TEXT_MOST);
            offset++;
            continue;
        }
        put_point_escaped(into, point, upper);
        offset += used;
    }
}

static unsigned char case_changed(unsigned char byte, uint8_t style) {
    bool letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
    bool hex_letter = (byte >= 'a' && byte <= 'f') || (byte >= 'A' && byte <= 'F');
    if (!letter || (!hex_letter && (style & 8) == 0)) {
        return byte;
    }
    return (unsigned char)(byte ^ 0x20);
}

static void put_transformed(fuzz_bytes *into, const unsigned char *bytes, size_t length, uint8_t style) {
    switch (style % 4) {
    case 0:
        put_bytes(into, (const char *)bytes, length, TEXT_MOST);
        return;
    case 1:
        for (size_t index = 0; index < length; index++) {
            put_escaped_byte(into, bytes[index], (uint8_t)(style >> 2 | 1));
        }
        return;
    case 2:
        for (size_t index = 0; index < length; index++) {
            unsigned char changed = case_changed(bytes[index], style);
            put_bytes(into, (const char *)&changed, 1, TEXT_MOST);
        }
        return;
    default:
        put_unicode_escaped(into, bytes, length, (style & 4) != 0);
    }
}

static void put_pieces(fuzz_input *input, bool apart) {
    size_t length = 0;
    const unsigned char *slice = slice_of(input, &length);
    size_t pieces = (size_t)(take(input) % PIECES_MOST) + 1;
    size_t offset = 0;
    for (size_t piece = 0; piece < pieces && offset < length; piece++) {
        size_t bytes = piece + 1 == pieces ? length - offset : take(input) % (length - offset + 1);
        put_transformed(&g_text, slice + offset, bytes, take(input));
        offset += bytes;
        if (apart) {
            put_symbol(&g_text, take(input) % ALPHABETS, take(input), TEXT_MOST);
        }
    }
}

static void put_operation(fuzz_input *input, size_t alphabet) {
    uint8_t operation = take(input) % OPERATIONS;
    size_t length = 0;
    if (operation < 2) {
        put_symbol(&g_text, alphabet, take(input), TEXT_MOST);
        put_symbol(&g_text, alphabet, take(input), TEXT_MOST);
    } else if (operation < 5) {
        const unsigned char *slice = slice_of(input, &length);
        put_transformed(&g_text, slice, length, take(input));
    } else if (operation < 7) {
        put_pieces(input, operation == 6);
    } else {
        const char *junk = g_junk[take(input) % JUNKS];
        put_bytes(&g_text, junk, strlen(junk), TEXT_MOST);
    }
}

static void build_text(fuzz_input *input, size_t alphabet) {
    g_text.len = 0;
    while (!exhausted(input) && g_text.len < TEXT_MOST) {
        put_operation(input, alphabet);
    }
}

static int model_hex(unsigned char byte) {
    const char *digits = "0123456789abcdef";
    const char *found = byte != 0 ? strchr(digits, byte >= 'A' && byte <= 'F' ? byte + 32 : byte) : NULL;
    return found == NULL ? NOT_HEX : (int)(found - digits);
}

static int32_t model_unit(const fuzz_bytes *text, size_t offset) {
    int32_t unit = 0;
    if (offset + 6 > text->len || text->bytes[offset] != '\\' || text->bytes[offset + 1] != 'u') {
        return NOT_HEX;
    }
    for (size_t index = offset + 2; index < offset + 6; index++) {
        if (model_hex(text->bytes[index]) == NOT_HEX) {
            return NOT_HEX;
        }
        unit = unit * 16 + model_hex(text->bytes[index]);
    }
    return unit;
}

static void model_put_point(uint32_t point) {
    unsigned char bytes[4];
    size_t length = point < 0x80 ? 1 : point < 0x800 ? 2 : point < 0x10000 ? 3 : 4;
    static const unsigned char leads[5] = {0, 0, 0xC0, 0xE0, 0xF0};
    for (size_t index = length; index > 1; index--) {
        bytes[index - 1] = (unsigned char)(0x80 | (point & 0x3F));
        point >>= 6;
    }
    bytes[0] = (unsigned char)(leads[length] | point);
    put_bytes(&g_decoded, (const char *)bytes, length, TEXT_ROOM);
}

static size_t model_short_escape(const fuzz_bytes *text, size_t offset) {
    const char *letters = "\"\\/bfnrt";
    const char *values = "\"\\/\b\f\n\r\t";
    const char *found;
    if (offset + 1 >= text->len || text->bytes[offset + 1] == 0) {
        return 0;
    }
    found = strchr(letters, text->bytes[offset + 1]);
    if (found == NULL) {
        return 0;
    }
    put_bytes(&g_decoded, values + (found - letters), 1, TEXT_ROOM);
    return 2;
}

static size_t model_escape(const fuzz_bytes *text, size_t offset) {
    int32_t unit = model_unit(text, offset);
    int32_t low = model_unit(text, offset + 6);
    size_t used = model_short_escape(text, offset);
    if (used > 0) {
        return used;
    }
    if (unit >= 0xD800 && unit <= 0xDBFF && low >= 0xDC00 && low <= 0xDFFF) {
        model_put_point(0x10000 + (uint32_t)((unit - 0xD800) * 0x400 + (low - 0xDC00)));
        return 12;
    }
    if (unit >= 0 && (unit < 0xD800 || unit > 0xDFFF)) {
        model_put_point((uint32_t)unit);
        return 6;
    }
    put_bytes(&g_decoded, "\\", 1, TEXT_ROOM);
    return 1;
}

static void model_decode(void) {
    size_t offset = 0;
    g_decoded.len = 0;
    while (offset < g_text.len) {
        if (g_text.bytes[offset] == '\\') {
            offset += model_escape(&g_text, offset);
            continue;
        }
        put_bytes(&g_decoded, (const char *)g_text.bytes + offset, 1, TEXT_ROOM);
        offset++;
    }
}

static unsigned char model_fold(unsigned char byte) {
    return byte >= 'A' && byte <= 'F' ? (unsigned char)(byte + 32) : byte;
}

static bool run_qualifies(const fuzz_bytes *stream, size_t from, const fuzz_bytes *value, size_t start) {
    bool decimal = true;
    bool hex = true;
    for (size_t length = 0; from + length < stream->len && start + length < value->len; length++) {
        unsigned char symbol = model_fold(stream->bytes[from + length]);
        if (symbol != model_fold(value->bytes[start + length])) {
            return false;
        }
        decimal = decimal && symbol >= '0' && symbol <= '9';
        hex = hex && model_hex(symbol) != NOT_HEX;
        if (length + 1 >= (decimal ? 12u : hex ? 10u : 8u)) {
            return true;
        }
    }
    return false;
}

static bool model_shares(const fuzz_bytes *stream, const fuzz_bytes *value) {
    for (size_t from = 0; from < stream->len; from++) {
        for (size_t start = 0; start < value->len; start++) {
            if (run_qualifies(stream, from, value, start)) {
                return true;
            }
        }
    }
    return false;
}

static bool model_finds(void) {
    model_decode();
    for (size_t value = 0; value < g_value_count; value++) {
        if (model_shares(&g_text, &g_values[value]) || model_shares(&g_decoded, &g_values[value])) {
            return true;
        }
    }
    return false;
}

static core_str_t view_of(const fuzz_bytes *bytes) {
    return (core_str_t){(const char *)bytes->bytes, bytes->len};
}

static bool holds_any(const fuzz_bytes *bytes, const char *wanted) {
    for (size_t index = 0; index < bytes->len; index++) {
        if (bytes->bytes[index] != 0 && strchr(wanted, bytes->bytes[index]) != NULL) {
            return true;
        }
    }
    return false;
}

static size_t value_minimum(const fuzz_bytes *value) {
    bool decimal = true;
    bool hex = true;
    for (size_t index = 0; index < value->len; index++) {
        decimal = decimal && value->bytes[index] >= '0' && value->bytes[index] <= '9';
        hex = hex && model_hex(value->bytes[index]) != NOT_HEX;
    }
    return decimal ? 12u : hex ? 10u : 8u;
}

static void check_text_shares(bool expected) {
    const fuzz_bytes *value = &g_values[0];
    if (g_value_count != 1 || g_text.len > CRED_PLAIN_TEXT_MAX || value->len < value_minimum(value)) {
        return;
    }
    if (holds_any(&g_text, "\\ABCDEF") || holds_any(value, "ABCDEF")) {
        return;
    }
    require(cred_text_shares(view_of(&g_text), view_of(value)) == expected);
}

static bool index_all_zero(void) {
    const unsigned char *bytes = (const unsigned char *)&g_index;
    for (size_t index = 0; index < sizeof g_index; index++) {
        if (bytes[index] != 0) {
            return false;
        }
    }
    return true;
}

static void check_index(void) {
    bool expected = model_finds();
    memset(&g_index, 0, sizeof g_index);
    for (size_t value = 0; value < g_value_count; value++) {
        cred_index_add(&g_index, view_of(&g_values[value]));
    }
    require(cred_index_finds(&g_index, view_of(&g_text)));
    cred_index_seal(&g_index);
    require(g_index.state == CRED_INDEX_SEALED);
    require(cred_index_finds(&g_index, view_of(&g_text)) == expected);
    check_text_shares(expected);
    g_inputs++;
    if (g_inputs % WIPE_EVERY == 0) {
        cred_index_wipe(&g_index);
        require(index_all_zero());
    }
}

static void copy_slice(fuzz_bytes *into, const fuzz_bytes *from, uint8_t start, uint8_t length) {
    size_t first = from->len > 0 ? start % from->len : 0;
    size_t bytes = length % SLICE_MOST;
    into->len = 0;
    put_bytes(into, (const char *)from->bytes + first, bytes < from->len - first ? bytes : from->len - first, VALUE_MOST);
}

static void run_raw(const uint8_t *data, size_t size) {
    size_t length = size - 4 < TEXT_MOST ? size - 4 : TEXT_MOST;
    memcpy(g_text.bytes, data + 4, length);
    g_text.len = length;
    model_decode();
    copy_slice(&g_values[0], &g_decoded, data[1], data[2]);
    copy_slice(&g_values[1], &g_text, data[2], data[3]);
    for (size_t index = 0; index < g_values[1].len; index++) {
        g_values[1].bytes[index] = case_changed(g_values[1].bytes[index], data[3]);
    }
    g_value_count = 1 + (data[0] & 1);
    check_index();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {data, size, 0};
    size_t alphabet;
    if (size >= 4 && (data[0] & RAW_MARK) == RAW_MARK) {
        run_raw(data, size);
        return 0;
    }
    alphabet = take(&input) % ALPHABETS;
    build_values(&input, alphabet);
    build_text(&input, alphabet);
    check_index();
    return 0;
}
