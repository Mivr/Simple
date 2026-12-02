#include "lib/fmt/cred/tests/credpair.h"

#include <stdio.h>
#include <string.h>

enum { ALPHABETS = 4, ESCAPE_BYTES = 6, HEX_DIGITS = 4, FIRST_VISIBLE = 0x21, LAST_VISIBLE = 0x7E, BODY_ROOM = 1024 };

enum { NO_SYMBOL = -1 };

static const char *const g_alphabets[ALPHABETS] = {
    "0123456789", "0123456789abcdefABCDEF", "abcdef0123456789-xyz",
    " !#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[]^_`abcdefghijklmnopqrstuvwxyz{|}~"};
static const unsigned char g_rules[] = {CRED_TAKEN, 0, 3, 0, 't', 'o', 'k', CRED_PLAIN_TEXT, 0, 5, 0, 0, 1, 0, 0, 'p'};
static const char g_lower_hex[] = "0123456789abcdef";
static const char g_upper_hex[] = "0123456789ABCDEF";

static uint16_t g_bounds[CREDPAIR_TEXT_MAX + 1];
static size_t g_bound_count;
static int g_symbols[CRED_PLAIN_TEXT_MAX];
static char g_body[BODY_ROOM];

core_str_t credpair_secret(const credpair *pair) {
    return (core_str_t){pair->secret, pair->secret_len};
}

core_str_t credpair_text(const credpair *pair) {
    return (core_str_t){pair->text, pair->text_len};
}

static size_t token_of(char symbol, uint8_t choice, bool escaped, char *token) {
    const char *digits = (choice & 0x40) != 0 ? g_upper_hex : g_lower_hex;
    unsigned char value = (unsigned char)symbol;
    if (!escaped || (choice & 0x80) == 0) {
        token[0] = symbol;
        return 1;
    }
    memcpy(token, "\\u00", HEX_DIGITS);
    token[4] = digits[value >> 4];
    token[5] = digits[value & 0x0F];
    return ESCAPE_BYTES;
}

static void build_text(credpair *pair, const uint8_t *data, size_t count, const char *alphabet) {
    size_t letters = strlen(alphabet);
    g_bounds[0] = 0;
    g_bound_count = 1;
    for (size_t index = 0; index < count; index++) {
        char token[ESCAPE_BYTES];
        size_t length = token_of(alphabet[data[index] % letters], data[index], pair->escaped, token);
        if (pair->text_len + length > CREDPAIR_TEXT_MAX - CREDPAIR_COPY_MAX) {
            return;
        }
        memcpy(pair->text + pair->text_len, token, length);
        pair->text_len += length;
        g_bounds[g_bound_count++] = (uint16_t)pair->text_len;
    }
}

static core_str_t slice_of(const char *from, size_t from_len, const uint8_t *header) {
    size_t start;
    size_t copy;
    if (from_len == 0) {
        return (core_str_t){from, 0};
    }
    start = header[2] % from_len;
    copy = header[1] % CREDPAIR_COPY_MAX;
    copy = copy < from_len - start ? copy : from_len - start;
    return (core_str_t){from + start, copy};
}

static void splice(char *into, size_t *into_len, size_t position, core_str_t slice) {
    memmove(into + position + slice.len, into + position, *into_len - position);
    memcpy(into + position, slice.ptr, slice.len);
    *into_len += slice.len;
}

static void splice_pair(credpair *pair, const uint8_t *header) {
    if (!pair->escaped && (header[0] & 0x08) != 0) {
        core_str_t slice = slice_of(pair->text, pair->text_len, header);
        splice(pair->secret, &pair->secret_len, header[3] % (pair->secret_len + 1), slice);
        return;
    }
    splice(pair->text, &pair->text_len, g_bounds[header[3] % g_bound_count], slice_of(pair->secret, pair->secret_len, header));
}

void credpair_build(credpair *pair, const uint8_t *data, size_t size) {
    const char *alphabet;
    size_t left;
    size_t letters;
    memset(pair, 0, sizeof *pair);
    if (size < CREDPAIR_HEADER) {
        return;
    }
    alphabet = g_alphabets[data[0] % ALPHABETS];
    letters = strlen(alphabet);
    pair->escaped = (data[0] & 0x04) != 0;
    left = size - CREDPAIR_HEADER;
    pair->secret_len = left / 2 < CREDPAIR_SECRET_MAX - CREDPAIR_COPY_MAX ? left / 2 : CREDPAIR_SECRET_MAX - CREDPAIR_COPY_MAX;
    for (size_t index = 0; index < pair->secret_len; index++) {
        pair->secret[index] = alphabet[data[CREDPAIR_HEADER + index] % letters];
    }
    build_text(pair, data + CREDPAIR_HEADER + pair->secret_len, left - pair->secret_len, alphabet);
    splice_pair(pair, data);
}

static int hex_value(char symbol) {
    char lower = symbol >= 'A' && symbol <= 'F' ? (char)(symbol + ('a' - 'A')) : symbol;
    const char *found = lower != '\0' ? strchr(g_lower_hex, lower) : NULL;
    return found == NULL ? NO_SYMBOL : (int)(found - g_lower_hex);
}

static int simple_escape(char kind) {
    return kind == '"' || kind == '\\' || kind == '/' ? (unsigned char)kind : NO_SYMBOL;
}

static size_t hex_digits_at(core_str_t text, size_t from, unsigned *value) {
    size_t digits = 0;
    *value = 0;
    while (digits < HEX_DIGITS && from + digits < text.len && hex_value(text.ptr[from + digits]) >= 0) {
        *value = *value * 16 + (unsigned)hex_value(text.ptr[from + digits]);
        digits++;
    }
    return digits;
}

static int model_escape(core_str_t text, size_t offset, size_t *used) {
    unsigned value = 0;
    size_t digits;
    if (offset + 1 >= text.len) {
        *used = 1;
        return NO_SYMBOL;
    }
    *used = 2;
    if (text.ptr[offset + 1] != 'u') {
        return simple_escape(text.ptr[offset + 1]);
    }
    digits = hex_digits_at(text, offset + 2, &value);
    *used = 2 + digits;
    return digits == HEX_DIGITS && value >= FIRST_VISIBLE && value <= LAST_VISIBLE ? (int)value : NO_SYMBOL;
}

static size_t model_decode(core_str_t text) {
    size_t count = 0;
    size_t offset = 0;
    while (offset < text.len && count < CRED_PLAIN_TEXT_MAX) {
        size_t used = 1;
        g_symbols[count] = (unsigned char)text.ptr[offset];
        if (text.ptr[offset] == '\\') {
            g_symbols[count] = model_escape(text, offset, &used);
        }
        count++;
        offset += used;
    }
    return count;
}

static size_t class_minimum(bool decimal, bool hex) {
    if (decimal) {
        return CRED_ECHO_DIGITS_MIN;
    }
    return hex ? CRED_ECHO_HEX_MIN : CRED_ECHO_MIN;
}

static bool run_from(size_t count, size_t position, core_str_t secret, size_t from) {
    bool decimal = true;
    bool hex = true;
    for (size_t length = 0; position + length < count && from + length < secret.len; length++) {
        int symbol = g_symbols[position + length];
        if (symbol != (unsigned char)secret.ptr[from + length]) {
            return false;
        }
        decimal = decimal && symbol >= '0' && symbol <= '9';
        hex = hex && hex_value((char)symbol) >= 0;
        if (length + 1 >= class_minimum(decimal, hex)) {
            return true;
        }
    }
    return false;
}

static bool model_equal(size_t count, core_str_t secret) {
    if (count != secret.len) {
        return false;
    }
    for (size_t index = 0; index < count; index++) {
        if (g_symbols[index] != (unsigned char)secret.ptr[index]) {
            return false;
        }
    }
    return true;
}

static bool model_runs(size_t count, core_str_t secret) {
    for (size_t position = 0; position < count; position++) {
        for (size_t from = 0; from < secret.len; from++) {
            if (run_from(count, position, secret, from)) {
                return true;
            }
        }
    }
    return false;
}

bool credpair_model_shares(core_str_t text, core_str_t secret) {
    size_t count;
    if (text.len > CRED_PLAIN_TEXT_MAX || secret.len > CRED_VALUE_MAX) {
        return true;
    }
    if ((text.ptr == NULL && text.len > 0) || (secret.ptr == NULL && secret.len > 0)) {
        return true;
    }
    if (secret.len == 0) {
        return false;
    }
    count = model_decode(text);
    return model_equal(count, secret) || model_runs(count, secret);
}

static core_str_t pair_body(const credpair *pair) {
    int written = snprintf(g_body, sizeof g_body, "{\"tok\":\"%.*s\",\"p\":\"%.*s\"}", (int)pair->secret_len, pair->secret,
                           (int)pair->text_len, pair->text);
    if (written <= 0 || (size_t)written >= sizeof g_body) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){g_body, (size_t)written};
}

static cred_rc expected_verdict(const credpair *pair) {
    for (size_t index = 0; index < pair->secret_len; index++) {
        unsigned char symbol = (unsigned char)pair->secret[index];
        if (symbol < FIRST_VISIBLE || symbol > LAST_VISIBLE) {
            return CRED_MALFORMED;
        }
    }
    return pair->secret_len > 0 ? CRED_OK : CRED_MALFORMED;
}

bool credpair_capture_agrees(const credpair *pair) {
    cred_captured captured;
    core_str_t body = pair_body(pair);
    core_str_t rules = {(const char *)g_rules, sizeof g_rules};
    bool refused;
    if (body.ptr == NULL || cred_capture(rules, body, &captured) != expected_verdict(pair)) {
        return false;
    }
    if (captured.plain_count != 1 || captured.plain_state[0] == CRED_PLAIN_ABSENT || captured.plain_state[0] == CRED_PLAIN_CUT) {
        return false;
    }
    refused = captured.plain_state[0] == CRED_PLAIN_REFUSED;
    return refused == cred_text_shares(credpair_text(pair), credpair_secret(pair));
}
