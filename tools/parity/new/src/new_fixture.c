#include "tools/parity/keys/config.h"
#include "tools/parity/keys/emails.h"
#include "tools/parity/keys/tokens.h"
#include "tools/parity/new/src/new_internal.h"

static const char https_prefix[] = "https://";
static const char keys_path[] = "/cdn-cgi/access/certs";

static core_str_t embedded(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static bool next_line(core_str_t *rest, core_str_t *line) {
    core_str_t tail;
    if (rest->len == 0) {
        return false;
    }
    if (!core_str_split_once(*rest, (core_str_t){"\n", 1}, line, &tail)) {
        *line = *rest;
        tail = (core_str_t){rest->ptr + rest->len, 0};
    }
    *rest = tail;
    return true;
}

static bool split_word(core_str_t line, core_str_t *head, core_str_t *tail) {
    return core_str_split_once(line, (core_str_t){" ", 1}, head, tail);
}

static bool find_field(core_str_t file, core_str_t key, core_str_t *value) {
    core_str_t rest = file;
    core_str_t line;
    core_str_t head;
    core_str_t tail;
    while (next_line(&rest, &line)) {
        if (split_word(line, &head, &tail) && core_str_eq(head, key)) {
            *value = tail;
            return true;
        }
    }
    return false;
}

static bool token_of(core_str_t name, core_str_t *token) {
    core_str_t row;
    core_str_t window;
    core_str_t keys;
    if (!find_field(embedded(parity_tokens, parity_tokens_len), name, &row)) {
        return false;
    }
    return split_word(row, &window, &row) && split_word(row, &keys, token) && token->len > 0;
}

static bool label_of_email(core_str_t email, core_str_t *label) {
    core_str_t rest = embedded(parity_emails, parity_emails_len);
    core_str_t line;
    core_str_t head;
    core_str_t tail;
    while (next_line(&rest, &line)) {
        if (split_word(line, &head, &tail) && core_str_eq(tail, email)) {
            *label = head;
            return true;
        }
    }
    return false;
}

bool new_token(core_str_t name, core_str_t *token) {
    core_str_t label;
    if (token_of(name, token)) {
        return true;
    }
    return label_of_email(name, &label) && token_of(label, token);
}

core_str_t new_issuer_host(void) {
    core_str_t issuer = {NULL, 0};
    size_t prefix = sizeof https_prefix - 1u;
    if (!find_field(embedded(parity_config, parity_config_len), core_str_from_cstr("issuer"), &issuer) ||
        !core_str_starts_with(issuer, (core_str_t){https_prefix, prefix})) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){issuer.ptr + prefix, issuer.len - prefix};
}

core_str_t new_keys_path(void) {
    return (core_str_t){keys_path, sizeof keys_path - 1u};
}
