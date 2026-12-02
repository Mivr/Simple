#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { SECRET_NAMES = 6, PLAIN_NAMES = 6, FIRST_VISIBLE = 0x21, LAST_VISIBLE = 0x7E, HEADER = 2, ESCAPE_BYTES = 6 };

typedef struct {
    const char *name;
    uint8_t kind;
    uint32_t most;
} plain_rule;

static const char *const g_secrets[SECRET_NAMES] = {"ses", "access_token", "data.session_id", "a", "data.a", "x-y"};
static const plain_rule g_plains[PLAIN_NAMES] = {
    {"expires_in", CRED_PLAIN_NUMBER, 86400},       {"status", CRED_PLAIN_TEXT, 8},  {"error_message", CRED_PLAIN_TEXT, 256},
    {"data.code", CRED_PLAIN_NUMBER, UINT32_MAX}, {"data.m", CRED_PLAIN_TEXT, 1}, {"b", CRED_PLAIN_TEXT, 12}};
static credfx_template g_rules;
static unsigned char g_decoded[CRED_PLAIN_TEXT_MAX];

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

static bool all_in(core_str_t text, const char *alphabet) {
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] == '\0' || strchr(alphabet, text.ptr[index]) == NULL) {
            return false;
        }
    }
    return true;
}

static size_t echo_minimum(core_str_t secret) {
    if (all_in(secret, "0123456789")) {
        return CRED_ECHO_DIGITS_MIN;
    }
    return all_in(secret, "0123456789abcdefABCDEF") ? CRED_ECHO_HEX_MIN : CRED_ECHO_MIN;
}

static bool holds(core_str_t text, core_str_t secret) {
    if (core_str_eq(text, secret)) {
        return true;
    }
    for (size_t offset = 0; secret.len >= echo_minimum(secret) && offset + secret.len <= text.len; offset++) {
        if (memcmp(text.ptr + offset, secret.ptr, secret.len) == 0) {
            return true;
        }
    }
    return false;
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

static bool piece_of(core_str_t piece, core_str_t secret) {
    if (piece.len == 0 || piece.len < echo_minimum(piece)) {
        return false;
    }
    for (size_t offset = 0; offset + piece.len <= secret.len; offset++) {
        if (memcmp(secret.ptr + offset, piece.ptr, piece.len) == 0) {
            return true;
        }
    }
    return false;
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
        require(!holds(handed, captured->values[which]));
        require(!piece_of(handed, captured->values[which]));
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

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    cred_captured captured;
    core_str_t body;
    core_str_t rules;
    cred_rc verdict;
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
