#include <string.h>

#include "lib/fmt/hmac/hmac.h"
#include "lib/fmt/pct/pct.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum { MESSAGE_BYTES = 256, MAC_BYTES = 32, HEX_BYTES = 64 };

static bool field_read(core_str_t pair, ij_field_t *field) {
    core_str_t name, value;
    core_buf_t decoded;
    memset(field, 0, sizeof *field);
    if (!core_str_split_once(pair, core_str_from_cstr("="), &name, &value) || name.len == 0) return false;
    if (name.len >= sizeof field->name) return false;
    memcpy(field->name, name.ptr, name.len);
    if (!core_buf_init(&decoded, field->value, sizeof field->value - 1)) return false;
    return url_pct_decode(&decoded, value) == URL_OK && !core_buf_overflow(&decoded);
}

bool ij_form_read(core_str_t body, ij_form_t *form) {
    core_str_t rest = body, pair;
    memset(form, 0, sizeof *form);
    while (rest.len > 0) {
        if (form->n_fields >= IJ_FIELDS_CAP) return false;
        (void)core_str_split_once(rest, core_str_from_cstr("&"), &pair, &rest);
        if (!field_read(pair, &form->fields[form->n_fields++])) return false;
    }
    return form->n_fields > 0;
}

const char *ij_form_value(const ij_form_t *form, const char *name) {
    for (size_t index = 0; index < form->n_fields; index++) {
        if (strcmp(form->fields[index].name, name) == 0) return form->fields[index].value;
    }
    return NULL;
}

bool ij_form_number(const ij_form_t *form, const char *name, int64_t *value) {
    const char *text = ij_form_value(form, name);
    if (text == NULL || text[0] == '\0' || (text[0] == '0' && text[1] != '\0')) return false;
    *value = 0;
    for (size_t pos = 0; text[pos] != '\0'; pos++) {
        if (text[pos] < '0' || text[pos] > '9' || pos > 15) return false;
        *value = *value * 10 + (text[pos] - '0');
    }
    return true;
}

bool ij_form_names(const ij_form_t *form, const char *const *names, size_t count) {
    if (form->n_fields != count) return false;
    for (size_t index = 0; index < count; index++) {
        if (strcmp(form->fields[index].name, names[index]) != 0) return false;
    }
    return true;
}

static void hex_of(const uint8_t mac[MAC_BYTES], char hex[HEX_BYTES + 1]) {
    static const char digits[] = "0123456789ABCDEF";
    for (size_t index = 0; index < MAC_BYTES; index++) {
        hex[index * 2] = digits[mac[index] >> 4];
        hex[index * 2 + 1] = digits[mac[index] & 15u];
    }
    hex[HEX_BYTES] = '\0';
}

bool ij_form_signed(const ij_form_t *form) {
    char message[MESSAGE_BYTES], hex[HEX_BYTES + 1];
    uint8_t mac[MAC_BYTES];
    core_buf_t text;
    core_str_t secret = ij_config_value(core_str_from_cstr("ICASH_SECRET"));
    const char *nonce = ij_form_value(form, "nonce"), *key = ij_form_value(form, "api_key");
    const char *signature = ij_form_value(form, "signature");
    if (nonce == NULL || key == NULL || signature == NULL) return false;
    (void)core_buf_init(&text, message, sizeof message);
    core_buf_put_str(&text, core_str_from_cstr(nonce));
    core_buf_put_str(&text, ij_config_value(core_str_from_cstr("ICASH_WAREHOUSE")));
    core_buf_put_str(&text, core_str_from_cstr(key));
    if (core_buf_overflow(&text)) return false;
    if (!hmac_sha256((const uint8_t *)secret.ptr, secret.len, (const uint8_t *)message, text.len, mac)) return false;
    hex_of(mac, hex);
    return strcmp(hex, signature) == 0;
}
