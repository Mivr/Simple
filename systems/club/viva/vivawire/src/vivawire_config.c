#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivawire/src/vivawire_internal.h"

static const char base64_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char basic_prefix[] = "Basic ";

typedef struct {
    core_str_t user;
    core_str_t password;
} viva_pair_t;

static uint8_t pair_byte(const viva_pair_t *pair, size_t index) {
    if (index < pair->user.len) return (uint8_t)pair->user.ptr[index];
    if (index == pair->user.len) return (uint8_t)':';
    return (uint8_t)pair->password.ptr[index - pair->user.len - 1u];
}

static void encode_group(const viva_pair_t *pair, size_t from, size_t total, char *out) {
    uint32_t bits = 0;
    size_t index, present = total - from < 3 ? total - from : 3;
    for (index = 0; index < 3; index++) {
        bits = (bits << 8) | (index < present ? pair_byte(pair, from + index) : 0u);
    }
    for (index = 0; index < 4; index++) {
        uint32_t sextet = (bits >> (18u - 6u * index)) & 0x3Fu;
        out[index] = index <= present ? base64_alphabet[sextet] : '=';
    }
}

static bool part_ok(core_str_t part) {
    return part.ptr != NULL && part.len > 0 && part.len < SIZE_MAX / 4u;
}

bool viva_basic_auth(core_str_t user, core_str_t password, char *out, size_t cap, size_t *len) {
    viva_pair_t pair = {user, password};
    size_t total, needed, from, written = sizeof basic_prefix - 1u;
    if (out == NULL || len == NULL || !part_ok(user) || !part_ok(password)) return false;
    total = user.len + 1u + password.len;
    needed = written + (total + 2u) / 3u * 4u;
    if (needed > cap) return false;
    memcpy(out, basic_prefix, written);
    for (from = 0; from < total; from += 3) {
        encode_group(&pair, from, total, out + written);
        written += 4;
    }
    *len = written;
    return true;
}

static bool next_part(core_str_t *rest, core_str_t *part) {
    core_str_t comma = {",", 1};
    core_str_t whole = *rest;
    if (rest->ptr == NULL) return false;
    if (!core_str_split_once(whole, comma, part, rest)) {
        *part = whole;
        rest->ptr = NULL;
        rest->len = 0;
    }
    return true;
}

static bool terminal_of(core_str_t part, uint32_t *terminal) {
    uint64_t value;
    if (part.len == 0 || part.ptr[0] == '0' || !viva_digits_u64(part, &value)) return false;
    if (value == 0 || value > UINT32_MAX) return false;
    *terminal = (uint32_t)value;
    return true;
}

static bool already_listed(const uint32_t *list, uint8_t count, uint32_t terminal) {
    uint8_t index;
    for (index = 0; index < count; index++) {
        if (list[index] == terminal) return true;
    }
    return false;
}

bool viva_terminals_parse(core_str_t text, uint32_t terminals[VIVA_TERMINALS_MAX], uint8_t *count) {
    uint32_t list[VIVA_TERMINALS_MAX];
    uint8_t found = 0;
    core_str_t rest = text, part;
    if (terminals == NULL || count == NULL || text.ptr == NULL || text.len == 0) return false;
    while (next_part(&rest, &part)) {
        uint32_t terminal;
        if (found == VIVA_TERMINALS_MAX || !terminal_of(part, &terminal)) return false;
        if (already_listed(list, found, terminal)) return false;
        list[found++] = terminal;
    }
    memset(terminals, 0, sizeof list);
    memcpy(terminals, list, sizeof list[0] * found);
    *count = found;
    return true;
}

static core_str_t config_value(const club_config_t *config, const char *key) {
    return config->get(config->ctx, core_str_from_cstr(key));
}

static bool present(core_str_t value) {
    return value.ptr != NULL && value.len > 0;
}

bool viva_start_day(const club_config_t *config, int64_t now_utc, int32_t *day) {
    core_str_t from;
    if (config == NULL || config->get == NULL || day == NULL || now_utc <= 0) return false;
    from = config_value(config, "VIVA_SALES_FROM");
    if (present(from)) return eutime_day_from_text(from, day);
    if (now_utc <= VIVA_DEFAULT_HISTORY_S) return false;
    *day = eutime_local_day(now_utc - VIVA_DEFAULT_HISTORY_S, CLUB_UTC_OFFSET_S);
    return true;
}

static bool printable(core_str_t value, size_t max, bool colon_ok) {
    size_t index;
    if (!present(value) || value.len > max) return false;
    for (index = 0; index < value.len; index++) {
        unsigned char byte = (unsigned char)value.ptr[index];
        if (byte < 0x21 || byte > 0x7E || (!colon_ok && byte == ':')) return false;
    }
    return true;
}

static bool terminals_load(const club_config_t *config, viva_creds_t *out) {
    core_str_t list = config_value(config, "VIVA_TILL_TERMINALS");
    if (!present(list)) return true;
    return viva_terminals_parse(list, out->terminals, &out->n_terminals);
}

bool viva_creds_load(const club_config_t *config, int64_t now_utc, viva_creds_t *out) {
    memset(out, 0, sizeof *out);
    out->merchant = config_value(config, "VIVA_MERCHANT_ID");
    out->api_key = config_value(config, "VIVA_API_KEY");
    if (!printable(out->merchant, VIVA_MERCHANT_MAX_BYTES, false)) return false;
    if (!printable(out->api_key, VIVA_KEY_MAX_BYTES, true)) return false;
    if (!terminals_load(config, out) || !viva_start_day(config, now_utc, &out->start_day)) return false;
    out->client = config_value(config, "VIVA_ACCOUNT_CLIENT_ID");
    out->secret = config_value(config, "VIVA_ACCOUNT_CLIENT_SECRET");
    out->account_on = printable(out->client, VIVA_CLIENT_MAX_BYTES, false) &&
                      printable(out->secret, VIVA_CLIENT_MAX_BYTES, true);
    return true;
}
