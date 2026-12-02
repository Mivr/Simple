#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/src/evcat_internal.h"

enum { HASH_HEX_DIGITS = 2 * EVCAT_HASH_BYTES };

static const uint64_t NEGATIVE_LIMIT = (uint64_t)INT64_MAX + 1;

bool evcat_line_length(const uint8_t *text, size_t remaining, size_t *len) {
    size_t window = remaining < EVCAT_LOCK_LINE_BYTES ? remaining : EVCAT_LOCK_LINE_BYTES;
    for (size_t offset = 0; offset < window; offset++) {
        if (text[offset] == '\n') {
            *len = offset;
            return true;
        }
    }
    return false;
}

static bool add_token(evcat_tokens *tokens, const uint8_t *start, size_t len) {
    if (len == 0 || tokens->count >= EVCAT_LOCK_MAX_TOKENS) return false;
    tokens->tokens[tokens->count].bytes = start;
    tokens->tokens[tokens->count].len = len;
    tokens->count++;
    return true;
}

bool evcat_split_tokens(const uint8_t *bytes, size_t len, evcat_tokens *tokens) {
    size_t start = 0;
    tokens->count = 0;
    for (size_t offset = 0; offset < len; offset++) {
        if (bytes[offset] != ' ') continue;
        if (!add_token(tokens, bytes + start, offset - start)) return false;
        start = offset + 1;
    }
    return add_token(tokens, bytes + start, len - start);
}

bool evcat_token_is(const evcat_token *token, const char *word) {
    size_t bytes = strlen(word);
    return token->len == bytes && memcmp(token->bytes, word, bytes) == 0;
}

static bool digit_at(const evcat_token *token, size_t position) {
    return token->bytes[position] >= '0' && token->bytes[position] <= '9';
}

bool evcat_token_unsigned(const evcat_token *token, uint64_t limit, uint64_t *value) {
    uint64_t total = 0;
    if (token->len == 0 || (token->len > 1 && token->bytes[0] == '0')) return false;
    for (size_t position = 0; position < token->len; position++) {
        uint64_t digit = (uint64_t)(token->bytes[position] - (uint8_t)'0');
        if (!digit_at(token, position) || digit > limit || total > (limit - digit) / 10) return false;
        total = total * 10 + digit;
    }
    *value = total;
    return true;
}

bool evcat_token_signed(const evcat_token *token) {
    evcat_token magnitude = {token->bytes + 1, token->len > 0 ? token->len - 1 : 0};
    uint64_t value = 0;
    if (token->len == 0 || token->bytes[0] != '-') return evcat_token_unsigned(token, INT64_MAX, &value);
    return evcat_token_unsigned(&magnitude, NEGATIVE_LIMIT, &value) && value != 0;
}

bool evcat_token_hex(const evcat_token *token) {
    if (token->len != HASH_HEX_DIGITS) return false;
    for (size_t position = 0; position < token->len; position++) {
        bool letter = token->bytes[position] >= 'a' && token->bytes[position] <= 'f';
        if (!digit_at(token, position) && !letter) return false;
    }
    return true;
}

bool evcat_token_name(const evcat_token *token) {
    char name[EV_MAX_NAME_BYTES + 1];
    if (token->len == 0 || token->len > EV_MAX_NAME_BYTES) return false;
    memcpy(name, token->bytes, token->len);
    name[token->len] = '\0';
    return evcat_name_bytes(name) == token->len && evcat_name_words(name) > 0;
}

bool evcat_token_names(const evcat_token *token, const char *name) {
    size_t bytes = evcat_name_bytes(name);
    return name != NULL && token->len == bytes && memcmp(token->bytes, name, bytes) == 0;
}

bool evcat_line_holds(const evcat_line *line, const uint8_t *bytes, size_t len) {
    return line->fits && line->used == len && memcmp(line->text, bytes, len) == 0;
}
