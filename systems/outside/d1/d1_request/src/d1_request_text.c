#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/d1/d1_request/src/d1_request_rules.h"

enum {
    CLOCK_AT = 11,
    SECONDS_END = 19,
    LAST_DAY = 84005,
    S_PER_HOUR = 3600,
    S_PER_MIN = 60,
    MIN_PER_HOUR = 60,
    MS_PER_S = 1000,
    DECIMAL = 10,
    HUNDRED = 100,
    NIBBLE = 4,
    LOW_NIBBLE = 0x0F,
    LOWER_CASE_STEP = 'a' - 'A'
};

static const int64_t ms_per_day = 86400000;
static const int64_t s_per_day = 86400;
static const char hex_digits[] = "0123456789abcdef";
static const uint8_t uuid_dash_at[4] = {8, 13, 18, 23};
static const uint8_t uuid_byte_at[D1_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};

size_t d1_request_uuid_text(const uint8_t identity[D1_ID_BYTES], char out[D1_REQUEST_UUID_ROOM]) {
    for (size_t dash = 0; dash < sizeof uuid_dash_at; dash++) out[uuid_dash_at[dash]] = '-';
    for (size_t place = 0; place < D1_ID_BYTES; place++) {
        out[uuid_byte_at[place]] = hex_digits[identity[place] >> NIBBLE];
        out[uuid_byte_at[place] + 1] = hex_digits[identity[place] & LOW_NIBBLE];
    }
    out[D1_REQUEST_UUID_TEXT_BYTES] = '\0';
    return D1_REQUEST_UUID_TEXT_BYTES;
}

static void put_two(char *out, int64_t value) {
    out[0] = (char)('0' + value / DECIMAL);
    out[1] = (char)('0' + value % DECIMAL);
}

static void put_clock(char *out, int64_t second_of_day) {
    put_two(out, second_of_day / S_PER_HOUR);
    out[2] = ':';
    put_two(out + 3, second_of_day / S_PER_MIN % MIN_PER_HOUR);
    out[5] = ':';
    put_two(out + 6, second_of_day % S_PER_MIN);
}

size_t d1_request_key_text(int64_t millis, char out[D1_REQUEST_KEY_TEXT_BYTES]) {
    int64_t day;
    int64_t rest;
    if (out == NULL || millis < 0 || millis >= (LAST_DAY + 1) * ms_per_day) return 0;
    day = millis / ms_per_day;
    rest = millis % ms_per_day;
    if (eutime_day_to_text((int32_t)day, out, D1_REQUEST_DAY_TEXT_BYTES) != D1_REQUEST_DAY_TEXT_BYTES) return 0;
    out[D1_REQUEST_DAY_TEXT_BYTES] = 'T';
    put_clock(out + CLOCK_AT, rest / MS_PER_S);
    out[SECONDS_END] = '.';
    out[SECONDS_END + 1] = (char)('0' + rest % MS_PER_S / HUNDRED);
    put_two(out + SECONDS_END + 2, rest % HUNDRED);
    return D1_REQUEST_KEY_TEXT_BYTES;
}

size_t d1_request_utc_text(int64_t utc, char out[D1_REQUEST_UTC_TEXT_BYTES]) {
    char key[D1_REQUEST_KEY_TEXT_BYTES];
    if (utc < 0 || utc >= (LAST_DAY + 1) * s_per_day) return 0;
    if (d1_request_key_text(utc * MS_PER_S, key) != D1_REQUEST_KEY_TEXT_BYTES) return 0;
    memcpy(out, key, SECONDS_END);
    out[SECONDS_END] = 'Z';
    return D1_REQUEST_UTC_TEXT_BYTES;
}

bool d1_request_clock_text(uint16_t minutes, char out[D1_REQUEST_CLOCK_TEXT_BYTES]) {
    if (minutes > D1_REQUEST_ARRIVAL_MAX) return false;
    put_two(out, minutes / MIN_PER_HOUR);
    out[2] = ':';
    put_two(out + 3, minutes % MIN_PER_HOUR);
    return true;
}

core_str_t d1_request_table_text(const char table[RESERVATIONS_TABLE_BYTES]) {
    size_t len = 0;
    while (len < RESERVATIONS_TABLE_BYTES && table[len] != '\0') len++;
    return (core_str_t){table, len};
}

static char lower(char letter) { return letter >= 'A' && letter <= 'Z' ? (char)(letter + LOWER_CASE_STEP) : letter; }

typedef struct email_room {
    char *bytes;
    size_t cap;
    size_t len;
} email_room;

static bool put_lower(email_room *room, core_str_t part, bool drop_dots) {
    for (size_t place = 0; place < part.len; place++) {
        if (drop_dots && part.ptr[place] == '.') continue;
        if (room->len == room->cap) return false;
        room->bytes[room->len++] = lower(part.ptr[place]);
    }
    return true;
}

static bool same_lower(core_str_t text, const char *literal) {
    size_t len = strlen(literal);
    if (text.len != len) return false;
    for (size_t place = 0; place < len; place++) {
        if (lower(text.ptr[place]) != literal[place]) return false;
    }
    return true;
}

static size_t single_at(core_str_t text) {
    size_t found = CORE_NPOS;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] != '@') continue;
        if (found != CORE_NPOS) return CORE_NPOS;
        found = place;
    }
    return found;
}

static bool put_normalized(core_str_t email, size_t at_sign, email_room *room) {
    core_str_t local = {email.ptr, at_sign};
    core_str_t domain = {email.ptr + at_sign + 1, email.len - at_sign - 1};
    size_t plus = core_str_find(local, core_str_from_cstr("+"));
    bool gmail = same_lower(domain, "gmail.com") || same_lower(domain, "googlemail.com");
    if (plus != CORE_NPOS) local.len = plus;
    if (!put_lower(room, local, gmail) || room->len == room->cap) return false;
    room->bytes[room->len++] = '@';
    return put_lower(room, domain, false);
}

size_t d1_request_normalized_email(core_str_t email, char *out, size_t cap) {
    core_str_t trimmed;
    size_t at_sign;
    email_room room = {.bytes = out, .cap = cap, .len = 0};
    bool fits;
    if (out == NULL || email.ptr == NULL) return 0;
    trimmed = core_str_trim(email);
    at_sign = single_at(trimmed);
    if (at_sign != CORE_NPOS && at_sign > 0 && at_sign + 1 < trimmed.len) {
        fits = put_normalized(trimmed, at_sign, &room);
    } else {
        fits = put_lower(&room, trimmed, false);
    }
    return fits ? room.len : 0;
}
