#include <string.h>

#include "lib/fmt/hmac/hmac.h"
#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum {
    ACCOUNT_BYTES = 32,
    TOKEN_MAX = 512,
    KEY_BYTES = 32,
    URL_AT = D1_UUID_TEXT_BYTES + 1,
    URL_MAX = 40,
    BRAND_NAME_MAX = 28,
    PRINTABLE_FIRST = 0x21,
    PRINTABLE_LAST = 0x7E,
    CONTROL_LAST = 0x1F,
    DELETE = 0x7F
};

static const char *const brand_keys[D1_BRANDS_MAX] = {"D1_BRAND_1", "D1_BRAND_2", "D1_BRAND_3", "D1_BRAND_4",
                                                       "D1_BRAND_5", "D1_BRAND_6", "D1_BRAND_7", "D1_BRAND_8"};

bool d1_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t pos = 0; pos < count; pos++) {
        if (bytes[pos] != 0) return false;
    }
    return true;
}

bool d1_uuid_lower(core_str_t text, uint8_t ident[D1_ID_BYTES]) {
    uint8_t parsed[D1_ID_BYTES];
    if (text.ptr == NULL || text.len != D1_UUID_TEXT_BYTES) return false;
    for (size_t pos = 0; pos < text.len; pos++) {
        if (text.ptr[pos] >= 'A' && text.ptr[pos] <= 'F') return false;
    }
    if (!club_id_from_uuid_text(parsed, text.ptr, text.len)) return false;
    memcpy(ident, parsed, sizeof parsed);
    return true;
}

static bool all_in(core_str_t text, uint8_t first, uint8_t last) {
    for (size_t pos = 0; pos < text.len; pos++) {
        uint8_t byte = (uint8_t)text.ptr[pos];
        if (byte < first || byte > last) return false;
    }
    return true;
}

static bool lower_hex(core_str_t text) {
    for (size_t pos = 0; pos < text.len; pos++) {
        char digit = text.ptr[pos];
        if (!((digit >= '0' && digit <= '9') || (digit >= 'a' && digit <= 'f'))) return false;
    }
    return true;
}

static bool brand_name_ok(core_str_t name) {
    for (size_t pos = 0; pos < name.len; pos++) {
        uint8_t byte = (uint8_t)name.ptr[pos];
        if (byte <= CONTROL_LAST || byte == DELETE) return false;
    }
    return name.len >= 1 && name.len <= BRAND_NAME_MAX && textparts_count(name) > 0;
}

static bool brand_parse(core_str_t value, uint8_t slot, d1_brand_t *out) {
    core_str_t rest, url, name;
    if (value.ptr == NULL || value.len <= URL_AT || value.ptr[D1_UUID_TEXT_BYTES] != ' ') return false;
    if (!d1_uuid_lower((core_str_t){value.ptr, D1_UUID_TEXT_BYTES}, out->outside)) return false;
    rest = (core_str_t){value.ptr + URL_AT, value.len - URL_AT};
    if (!core_str_split_once(rest, core_str_from_cstr(" "), &url, &name)) return false;
    if (url.len < 1 || url.len > URL_MAX || !all_in(url, PRINTABLE_FIRST, PRINTABLE_LAST)) return false;
    if (!brand_name_ok(name)) return false;
    memset(&out->brand, 0, sizeof out->brand);
    out->brand.brand = slot;
    memcpy(out->brand.name, name.ptr, name.len);
    memcpy(out->brand.url_base, url.ptr, url.len);
    return true;
}

static bool manage_key_ok(core_str_t text) {
    uint8_t key[KEY_BYTES];
    volatile uint8_t *wipe = key;
    bool good = text.ptr != NULL && hmac_hex_decode(text.ptr, text.len, key);
    for (size_t pos = 0; good && pos < sizeof key; pos++) wipe[pos] = 0;
    return good;
}

static bool required_ok(const d1_config_t *config) {
    uint8_t database[D1_ID_BYTES];
    if (config->account.len != ACCOUNT_BYTES || !lower_hex(config->account)) return false;
    if (!d1_uuid_lower(config->database, database)) return false;
    if (config->token.len < 1 || config->token.len > TOKEN_MAX || !all_in(config->token, PRINTABLE_FIRST, PRINTABLE_LAST)) {
        return false;
    }
    return manage_key_ok(config->manage_key);
}

static bool brands_ok(const d1_config_t *config) {
    uint8_t seen[D1_BRANDS_MAX][D1_ID_BYTES];
    d1_brand_t brand;
    size_t n_seen = 0;
    for (size_t slot = 0; slot < D1_BRANDS_MAX; slot++) {
        if (config->brand[slot].len == 0) continue;
        if (!brand_parse(config->brand[slot], (uint8_t)(slot + 1), &brand)) return false;
        for (size_t other = 0; other < n_seen; other++) {
            if (memcmp(seen[other], brand.outside, D1_ID_BYTES) == 0) return false;
        }
        memcpy(seen[n_seen++], brand.outside, D1_ID_BYTES);
    }
    return true;
}

static core_str_t value_of(const club_config_t *config, const char *key) {
    core_str_t value = config->get(config->ctx, core_str_from_cstr(key));
    if (value.ptr == NULL) value.len = 0;
    return value;
}

bool d1_config_read(const club_config_t *config, d1_config_t *out) {
    out->account = value_of(config, "D1_ACCOUNT");
    out->database = value_of(config, "D1_DATABASE");
    out->token = value_of(config, "D1_TOKEN");
    out->manage_key = value_of(config, "D1_MANAGE_KEY");
    for (size_t slot = 0; slot < D1_BRANDS_MAX; slot++) out->brand[slot] = value_of(config, brand_keys[slot]);
    return required_ok(out) && brands_ok(out);
}

void d1_session_load(d1wire_session_t *session, const d1_config_t *config) {
    memset(session, 0, sizeof *session);
    for (size_t slot = 0; slot < D1_BRANDS_MAX; slot++) {
        if (config->brand[slot].len == 0) continue;
        if (brand_parse(config->brand[slot], (uint8_t)(slot + 1), &session->brand[session->n_brands])) {
            session->n_brands++;
        }
    }
}

bool d1_brand_slot(const d1wire_session_t *session, const uint8_t ident[D1_ID_BYTES], uint8_t *slot) {
    size_t count = session->n_brands < D1_BRANDS_MAX ? session->n_brands : D1_BRANDS_MAX;
    for (size_t pos = 0; pos < count; pos++) {
        uint8_t brand = session->brand[pos].brand.brand;
        if (brand >= 1 && brand <= D1_BRANDS_MAX && memcmp(session->brand[pos].outside, ident, D1_ID_BYTES) == 0) {
            *slot = brand;
            return true;
        }
    }
    return false;
}
