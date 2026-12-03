#include <string.h>

#include "tools/parity/keys/config.h"
#include "tools/parity/keys/emails.h"
#include "tools/parity/keys/jwks.h"
#include "tools/parity/keys/tokens.h"
#include "tools/parity/old/src/old_internal.h"

static const char https_prefix[] = "https://";

static core_str_t embedded(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool old_next_line(core_str_t *rest, core_str_t *line) {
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

bool old_split_word(core_str_t line, core_str_t *head, core_str_t *tail) {
    return core_str_split_once(line, (core_str_t){" ", 1}, head, tail);
}

static bool find_field(core_str_t file, core_str_t key, core_str_t *value) {
    core_str_t rest = file;
    core_str_t line;
    core_str_t head;
    core_str_t tail;
    while (old_next_line(&rest, &line)) {
        if (old_split_word(line, &head, &tail) && core_str_eq(head, key)) {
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
    return old_split_word(row, &window, &row) && old_split_word(row, &keys, token) && token->len > 0;
}

static bool name_of_email(core_str_t email, core_str_t *name) {
    core_str_t rest = embedded(parity_emails, parity_emails_len);
    core_str_t line;
    core_str_t head;
    core_str_t tail;
    while (old_next_line(&rest, &line)) {
        if (old_split_word(line, &head, &tail) && core_str_eq(tail, email)) {
            *name = head;
            return true;
        }
    }
    return false;
}

bool old_token(core_str_t name, core_str_t *token) {
    core_str_t label;
    if (token_of(name, token)) {
        return true;
    }
    return name_of_email(name, &label) && token_of(label, token);
}

core_str_t old_setting(const char *key) {
    core_str_t value = {NULL, 0};
    if (!find_field(embedded(parity_config, parity_config_len), core_str_from_cstr(key), &value)) {
        return (core_str_t){NULL, 0};
    }
    return value;
}

core_str_t old_issuer_host(void) {
    core_str_t issuer = old_setting("issuer");
    size_t prefix = sizeof https_prefix - 1u;
    if (!core_str_starts_with(issuer, (core_str_t){https_prefix, prefix})) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){issuer.ptr + prefix, issuer.len - prefix};
}

core_str_t old_jwks(void) {
    return embedded(parity_jwks, parity_jwks_len);
}

static void put_setting(core_buf_t *out, const char *key, const char *setting) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, '=');
    core_buf_put_str(out, old_setting(setting));
    core_buf_put_char(out, '\n');
}

bool old_credentials_text(core_buf_t *out) {
    core_buf_put_str(out, core_str_from_cstr("ACCESS_MODE=enforce\n"));
    put_setting(out, "ACCESS_ISSUER", "issuer");
    put_setting(out, "ACCESS_AUDIENCE", "audience");
    put_setting(out, "ACCESS_READER_CLIENT_ID", "reader_client_id");
    return !core_buf_overflow(out) && old_setting("issuer").len > 0 && old_setting("audience").len > 0;
}
