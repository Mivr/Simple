#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { SECRET_NAMES = 6, PLAIN_NAMES = 6, FIRST_VISIBLE = 0x21, LAST_VISIBLE = 0x7E, HEADER = 2, ESCAPE_BYTES = 6 };

typedef struct plain_rule {
    const char *name;
    uint8_t kind;
    uint32_t most;
} plain_rule;

static const char *const g_secrets[SECRET_NAMES] = {"ses", "access_token", "data.session_id", "a", "data.a", "x-y"};
static const plain_rule g_plains[PLAIN_NAMES] = {
    {"expires_in", CRED_PLAIN_NUMBER, 86400},       {"status", CRED_PLAIN_TEXT, 8},  {"error_message", CRED_PLAIN_TEXT, 256},
    {"data.code", CRED_PLAIN_NUMBER, UINT32_MAX}, {"data.m", CRED_PLAIN_TEXT, 1}, {"b", CRED_PLAIN_TEXT, 12}};
enum { BUILT_HEADER = 3, ALPHABETS = 3, BUILT_SECRET_MAX = 512, BUILT_TEXT_MAX = 200, BUILT_COPY_MAX = 16, BUILT_ROOM = 1024 };

typedef struct built_fields {
    char secret[BUILT_SECRET_MAX];
    size_t secret_len;
    char text[BUILT_TEXT_MAX + BUILT_COPY_MAX];
    size_t text_len;
} built_fields;

static const char *const g_alphabets[ALPHABETS] = {
    "0123456789", "0123456789abcdef",
    "!#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[]^_`abcdefghijklmnopqrstuvwxyz{|}~"};
static credfx_template g_rules;
static unsigned char g_decoded[CRED_PLAIN_TEXT_MAX];
static built_fields g_fields;
static char g_built_body[BUILT_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void add_plain(const plain_rule *rule) {
    unsigned char payload[4 + 16];
    size_t length = strlen(rule->name);
    for (size_t index = 0; index < 4; index++) {
        payload[index] = (unsigned char)(rule->most >> (8 * index));
    }
    memcpy(payload + 4, rule->name, length);
    credfx_raw(&g_rules, rule->kind, (core_str_t){(const char *)payload, 4 + length});
}

static core_str_t built_rules(uint8_t secrets, uint8_t plains) {
    credfx_clear(&g_rules);
    for (size_t index = 0; index < (size_t)(secrets % 6); index++) {
        credfx_text(&g_rules, CRED_TAKEN, g_secrets[(index + (secrets >> 3)) % SECRET_NAMES]);
    }
    for (size_t index = 0; index < (size_t)(plains % 6); index++) {
        add_plain(&g_plains[(index + (plains >> 3)) % PLAIN_NAMES]);
    }
    return credfx_str(&g_rules);
}

static core_str_t rules_from(const uint8_t *data, core_str_t *body) {
    size_t own = data[1];
    core_str_t rules;
    if ((data[0] & 0x80) == 0 || body->len < own) {
        return built_rules(data[0] & 0x3F, (uint8_t)(data[1] & 0x3F));
    }
    rules = (core_str_t){body->ptr, own};
    body->ptr += own;
    body->len -= own;
    return rules;
}

static bool inside(core_str_t value, core_str_t body) {
    return value.ptr >= body.ptr && value.ptr + value.len <= body.ptr + body.len;
}

static bool quoted(core_str_t value, core_str_t body) {
    bool within = value.ptr > body.ptr && value.ptr + value.len < body.ptr + body.len;
    return within && value.ptr[-1] == '"' && value.ptr[value.len] == '"';
}

static bool value_sound(core_str_t value, core_str_t body) {
    if (!quoted(value, body) || value.len == 0 || value.len > CRED_VALUE_MAX) {
        return false;
    }
    for (size_t index = 0; index < value.len; index++) {
        unsigned char symbol = (unsigned char)value.ptr[index];
        if (symbol == '\\' || symbol < FIRST_VISIBLE || symbol > LAST_VISIBLE) {
            return false;
        }
    }
    return true;
}

static size_t class_minimum(bool decimal, bool hex) {
    if (decimal) {
        return CRED_ECHO_DIGITS_MIN;
    }
    return hex ? CRED_ECHO_HEX_MIN : CRED_ECHO_MIN;
}

static bool run_from(core_str_t text, size_t position, core_str_t secret, size_t from) {
    bool decimal = true;
    bool hex = true;
    for (size_t length = 0; position + length < text.len && from + length < secret.len; length++) {
        char symbol = text.ptr[position + length];
        if (symbol != secret.ptr[from + length]) {
            return false;
        }
        decimal = decimal && symbol != '\0' && strchr("0123456789", symbol) != NULL;
        hex = hex && symbol != '\0' && strchr("0123456789abcdefABCDEF", symbol) != NULL;
        if (length + 1 >= class_minimum(decimal, hex)) {
            return true;
        }
    }
    return false;
}

static bool shares_run(core_str_t text, core_str_t secret) {
    for (size_t position = 0; position < text.len; position++) {
        for (size_t from = 0; from < secret.len; from++) {
            if (run_from(text, position, secret, from)) {
                return true;
            }
        }
    }
    return false;
}

static bool violates(core_str_t text, core_str_t secret) {
    return core_str_eq(text, secret) || shares_run(text, secret);
}

static unsigned nibble(char symbol) {
    if (symbol >= '0' && symbol <= '9') {
        return (unsigned)(symbol - '0');
    }
    return (unsigned)((symbol | 0x20) - 'a' + 10) & 0x0F;
}

static unsigned char escape_value(core_str_t text, size_t offset, size_t *used) {
    unsigned value = 0;
    *used = text.len - offset < 2 ? 1 : 2;
    if (*used == 1 || text.ptr[offset + 1] != 'u') {
        return *used == 2 && text.ptr[offset + 1] != '\0' && strchr("\"\\/", text.ptr[offset + 1]) != NULL
                   ? (unsigned char)text.ptr[offset + 1]
                   : 0;
    }
    require(text.len - offset >= ESCAPE_BYTES);
    *used = ESCAPE_BYTES;
    for (size_t index = 2; index < ESCAPE_BYTES; index++) {
        value = value * 16 + nibble(text.ptr[offset + index]);
    }
    return value >= FIRST_VISIBLE && value <= LAST_VISIBLE ? (unsigned char)value : 0;
}

static core_str_t decoded_text(core_str_t text, unsigned char *decoded) {
    size_t count = 0;
    size_t offset = 0;
    while (offset < text.len) {
        size_t used = 1;
        require(count < CRED_PLAIN_TEXT_MAX);
        decoded[count] = (unsigned char)text.ptr[offset];
        if (text.ptr[offset] == '\\') {
            decoded[count] = escape_value(text, offset, &used);
        }
        count++;
        offset += used;
    }
    return (core_str_t){(const char *)decoded, count};
}

static void check_plain(const cred_captured *captured, uint8_t index, core_str_t body) {
    uint8_t state = captured->plain_state[index];
    core_str_t text = captured->plain_text[index];
    require(state <= CRED_PLAIN_REFUSED);
    require(captured->plain_names[index].len >= 1);
    if (state == CRED_PLAIN_ABSENT || state == CRED_PLAIN_REFUSED) {
        require(text.ptr == NULL && text.len == 0 && captured->plain_number[index] == 0);
        return;
    }
    require(text.len == 0 || inside(text, body));
    require(text.len <= CRED_PLAIN_TEXT_MAX);
    core_str_t handed = decoded_text(text, g_decoded);
    for (uint8_t which = 0; which < captured->count; which++) {
        require(!violates(handed, captured->values[which]));
    }
}

static void check_captured(cred_rc verdict, const cred_captured *captured, core_str_t body) {
    require(captured->plain_count <= CRED_PLAIN_MAX);
    for (uint8_t index = 0; index < captured->plain_count; index++) {
        check_plain(captured, index, body);
    }
    if (verdict != CRED_OK) {
        require(captured->count == 0 && captured->values[0].ptr == NULL && captured->names[0].ptr == NULL);
        return;
    }
    require(captured->count <= CRED_RULES);
    for (uint8_t index = 0; index < captured->count; index++) {
        require(value_sound(captured->values[index], body));
        require(captured->names[index].len >= 1 && captured->names[index].len <= CRED_RULE_NAME_MAX);
    }
}

static void map_bytes(const uint8_t *data, size_t count, const char *alphabet, char *out) {
    size_t letters = strlen(alphabet);
    for (size_t index = 0; index < count; index++) {
        out[index] = alphabet[data[index] % letters];
    }
}

static void splice_secret(size_t from, size_t copy, size_t position) {
    memmove(g_fields.text + position + copy, g_fields.text + position, g_fields.text_len - position);
    memcpy(g_fields.text + position, g_fields.secret + from, copy);
    g_fields.text_len += copy;
}

static void build_fields(const uint8_t *data, size_t size) {
    const char *alphabet = g_alphabets[data[1] % ALPHABETS];
    size_t left = size - BUILT_HEADER;
    size_t secret_len = left / 2 < BUILT_SECRET_MAX ? left / 2 : BUILT_SECRET_MAX;
    size_t text_len = left - secret_len < BUILT_TEXT_MAX ? left - secret_len : BUILT_TEXT_MAX;
    map_bytes(data + BUILT_HEADER, secret_len, alphabet, g_fields.secret);
    map_bytes(data + BUILT_HEADER + secret_len, text_len, alphabet, g_fields.text);
    g_fields.secret_len = secret_len;
    g_fields.text_len = text_len;
    if (secret_len > 0) {
        size_t from = data[2] % secret_len;
        size_t copy = (size_t)(data[1] / ALPHABETS) % BUILT_COPY_MAX;
        copy = copy < secret_len - from ? copy : secret_len - from;
        splice_secret(from, copy, (size_t)(data[0] & 0x3F) % (text_len + 1));
    }
}

static core_str_t built_body(void) {
    int written = snprintf(g_built_body, sizeof g_built_body, "{\"tok\":\"%.*s\",\"error_message\":\"%.*s\"}",
                           (int)g_fields.secret_len, g_fields.secret, (int)g_fields.text_len, g_fields.text);
    require(written > 0 && (size_t)written < sizeof g_built_body);
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(&g_plains[2]);
    return (core_str_t){g_built_body, (size_t)written};
}

static void run_built(const uint8_t *data, size_t size, cred_captured *captured) {
    core_str_t secret;
    core_str_t body;
    cred_rc verdict;
    build_fields(data, size);
    body = built_body();
    verdict = cred_capture(credfx_str(&g_rules), body, captured);
    check_captured(verdict, captured, body);
    if (verdict != CRED_OK) {
        require(g_fields.secret_len == 0);
        return;
    }
    secret = (core_str_t){g_fields.secret, g_fields.secret_len};
    require(captured->count == 1 && core_str_eq(captured->values[0], secret));
    bool expected = violates((core_str_t){g_fields.text, g_fields.text_len}, secret);
    require((captured->plain_state[0] == CRED_PLAIN_REFUSED) == expected);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    cred_captured captured;
    core_str_t body;
    core_str_t rules;
    cred_rc verdict;
    if (size >= BUILT_HEADER && (data[0] & 0xC0) == 0x40) {
        run_built(data, size, &captured);
        return 0;
    }
    if (size < HEADER) {
        return 0;
    }
    body = (core_str_t){(const char *)data + HEADER, size - HEADER};
    rules = rules_from(data, &body);
    verdict = cred_capture(rules, body, &captured);
    require(verdict <= CRED_TWICE);
    check_captured(verdict, &captured, body);
    return 0;
}
