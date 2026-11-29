#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/hmac/hmac.h"
#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum {
    MAC_BYTES = 32,
    KEY_BYTES = 32,
    BASE64_GROUP_BYTES = 3,
    BASE64_GROUP_CHARS = 4,
    SIX_BITS = 63,
    DAY_TEXT_BYTES = 10,
    MONTH_DAY_AT = 5,
    MONTH_DAY_BYTES = 5,
    CONTINUATION_MASK = 0xC0,
    CONTINUATION_BITS = 0x80,
    LOWER_CASE_STEP = 'a' - 'A'
};

static const uint64_t fnv_basis = 0xcbf29ce484222325u;
static const uint64_t fnv_prime = 0x100000001b3u;
static const char base64url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

uint64_t d1wire_notes_hash(core_str_t notes) {
    uint64_t hash = fnv_basis;
    if (notes.ptr == NULL) return hash;
    for (size_t pos = 0; pos < notes.len; pos++) {
        hash ^= (uint8_t)notes.ptr[pos];
        hash *= fnv_prime;
    }
    return hash;
}

core_str_t d1_cut(core_str_t text, size_t max) {
    size_t cut = max;
    if (text.len <= max) return text;
    while (cut > 0 && ((uint8_t)text.ptr[cut] & CONTINUATION_MASK) == CONTINUATION_BITS) cut--;
    return (core_str_t){text.ptr, cut};
}

static bool is_space(uint8_t byte) { return byte == ' ' || (byte >= '\t' && byte <= '\r'); }

static char slug_char(uint8_t byte) {
    if (byte >= 'A' && byte <= 'Z') return (char)(byte + LOWER_CASE_STEP);
    if ((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9')) return (char)byte;
    if (byte == '-' || is_space(byte)) return '-';
    return '\0';
}

size_t d1_slug_body(core_str_t name, char body[D1_SLUG_BODY_MAX], bool *fits) {
    size_t len = 0;
    *fits = true;
    for (size_t pos = 0; pos < name.len; pos++) {
        char next = slug_char((uint8_t)name.ptr[pos]);
        if (next == '\0' || (next == '-' && len > 0 && body[len - 1] == '-')) continue;
        if (len == D1_SLUG_BODY_MAX) {
            *fits = false;
            return 0;
        }
        body[len++] = next;
    }
    return len;
}

size_t d1_slug_join(const char *body, size_t len, bool fits, int32_t local_day, char out[CAL_TEXT]) {
    char day[DAY_TEXT_BYTES];
    memset(out, 0, CAL_TEXT);
    if (!fits || len > D1_SLUG_BODY_MAX || eutime_day_to_text(local_day, day, sizeof day) != DAY_TEXT_BYTES) return 0;
    memcpy(out, body, len);
    out[len] = '-';
    memcpy(out + len + 1, day + MONTH_DAY_AT, MONTH_DAY_BYTES);
    return len + D1_SLUG_SUFFIX_BYTES;
}

size_t d1wire_slug(core_str_t name, int32_t local_day, char out[CAL_TEXT]) {
    char body[D1_SLUG_BODY_MAX];
    core_str_t trimmed = name.ptr == NULL ? (core_str_t){NULL, 0} : core_str_trim(name);
    bool fits;
    size_t len;
    if (out == NULL) return 0;
    len = d1_slug_body(trimmed, body, &fits);
    return d1_slug_join(body, len, fits, local_day, out);
}

static char lower(char letter) { return letter >= 'A' && letter <= 'Z' ? (char)(letter + LOWER_CASE_STEP) : letter; }

static bool put_lower(char *out, size_t cap, size_t *len, core_str_t part, bool drop_dots) {
    for (size_t pos = 0; pos < part.len; pos++) {
        if (drop_dots && part.ptr[pos] == '.') continue;
        if (*len == cap) return false;
        out[(*len)++] = lower(part.ptr[pos]);
    }
    return true;
}

static bool same_lower(core_str_t text, const char *literal) {
    size_t len = strlen(literal);
    if (text.len != len) return false;
    for (size_t pos = 0; pos < len; pos++) {
        if (lower(text.ptr[pos]) != literal[pos]) return false;
    }
    return true;
}

static size_t single_at(core_str_t text) {
    size_t found = CORE_NPOS;
    for (size_t pos = 0; pos < text.len; pos++) {
        if (text.ptr[pos] != '@') continue;
        if (found != CORE_NPOS) return CORE_NPOS;
        found = pos;
    }
    return found;
}

static bool put_normalized(core_str_t email, size_t pos, char *out, size_t cap, size_t *len) {
    core_str_t local = {email.ptr, pos};
    core_str_t domain = {email.ptr + pos + 1, email.len - pos - 1};
    size_t plus = core_str_find(local, core_str_from_cstr("+"));
    bool gmail = same_lower(domain, "gmail.com") || same_lower(domain, "googlemail.com");
    if (plus != CORE_NPOS) local.len = plus;
    if (!put_lower(out, cap, len, local, gmail) || *len == cap) return false;
    out[(*len)++] = '@';
    return put_lower(out, cap, len, domain, false);
}

size_t d1wire_normalized_email(core_str_t email, char *out, size_t cap) {
    core_str_t trimmed;
    size_t pos, len = 0;
    bool fits;
    if (out == NULL || email.ptr == NULL) return 0;
    trimmed = core_str_trim(email);
    pos = single_at(trimmed);
    if (pos != CORE_NPOS && pos > 0 && pos + 1 < trimmed.len) {
        fits = put_normalized(trimmed, pos, out, cap, &len);
    } else {
        fits = put_lower(out, cap, &len, trimmed, false);
    }
    return fits ? len : 0;
}

static void forget(uint8_t *bytes, size_t count) {
    volatile uint8_t *wipe = bytes;
    for (size_t pos = 0; pos < count; pos++) wipe[pos] = 0;
}

static void base64url_18(const uint8_t *bytes, char out[D1_TOKEN_TEXT_BYTES]) {
    for (size_t group = 0; group < D1_TOKEN_RAW_BYTES / BASE64_GROUP_BYTES; group++) {
        const uint8_t *input = bytes + group * BASE64_GROUP_BYTES;
        uint32_t bits = (uint32_t)input[0] << 16 | (uint32_t)input[1] << 8 | input[2];
        char *chars = out + group * BASE64_GROUP_CHARS;
        chars[0] = base64url[bits >> 18 & SIX_BITS];
        chars[1] = base64url[bits >> 12 & SIX_BITS];
        chars[2] = base64url[bits >> 6 & SIX_BITS];
        chars[3] = base64url[bits & SIX_BITS];
    }
}

bool d1wire_manage_token(core_str_t key_hex, const uint8_t ident[16], char out[D1_TOKEN_TEXT_BYTES]) {
    uint8_t key[KEY_BYTES], mac[MAC_BYTES];
    char uuid[D1_UUID_ROOM];
    bool made;
    if (ident == NULL || out == NULL || key_hex.ptr == NULL || !hmac_hex_decode(key_hex.ptr, key_hex.len, key)) {
        return false;
    }
    made = club_id_to_uuid_text(ident, uuid, sizeof uuid) == D1_UUID_TEXT_BYTES &&
           hmac_sha256(key, sizeof key, (const uint8_t *)uuid, D1_UUID_TEXT_BYTES, mac);
    if (made) base64url_18(mac, out);
    forget(key, sizeof key);
    forget(mac, sizeof mac);
    return made;
}
