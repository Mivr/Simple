#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

enum {
    WHOLE_DIGITS_MAX = 13,
    FRACTION_DIGITS_MAX = 6,
    TIME_FRACTION_MAX = 7,
    U64_DIGITS_MAX = 20,
    SECONDS_PER_DAY = 86400,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_MINUTE = 60,
    DATE_BYTES = 10,
    CLOCK_AT = 11,
    LOCAL_TEXT_BYTES = 19,
    MICRO_PER_CENT = 10000,
    CENTS_PER_WHOLE = 100,
    ZONE_BYTES = 6
};

static const uint32_t micro_scale[FRACTION_DIGITS_MAX + 1] = {1000000, 100000, 10000, 1000, 100, 10, 1};

static bool is_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static size_t digits_at(core_str_t text, size_t position) {
    size_t end = position;
    while (end < text.len && is_digit(text.ptr[end])) end++;
    return end - position;
}

static uint64_t digits_value(const char *text, size_t count) {
    uint64_t value = 0;
    for (size_t place = 0; place < count; place++) value = value * 10u + (uint64_t)(text[place] - '0');
    return value;
}

bool viva_parse_digits_u64(core_str_t text, uint64_t *value) {
    uint64_t parsed = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > U64_DIGITS_MAX || digits_at(text, 0) != text.len) return false;
    for (size_t place = 0; place < text.len; place++) {
        uint64_t digit = (uint64_t)(text.ptr[place] - '0');
        if (parsed > (UINT64_MAX - digit) / 10u) return false;
        parsed = parsed * 10u + digit;
    }
    *value = parsed;
    return true;
}

static int64_t rounded_cents(bool negative, uint64_t whole, uint32_t micro) {
    uint64_t magnitude = whole * CENTS_PER_WHOLE + micro / MICRO_PER_CENT;
    if ((micro % MICRO_PER_CENT) * 2u >= MICRO_PER_CENT) magnitude++;
    return negative ? -(int64_t)magnitude : (int64_t)magnitude;
}

static bool fraction_micro(core_str_t number, size_t dot, uint32_t *micro) {
    size_t fraction;
    if (number.ptr[dot] != '.') return false;
    fraction = digits_at(number, dot + 1);
    if (fraction == 0 || fraction > FRACTION_DIGITS_MAX || dot + 1 + fraction != number.len) return false;
    *micro = (uint32_t)digits_value(number.ptr + dot + 1, fraction) * micro_scale[fraction];
    return true;
}

bool viva_parse_cents(core_str_t number, int64_t *cents) {
    size_t position, whole;
    uint32_t micro = 0;
    if (number.ptr == NULL || number.len == 0) return false;
    position = number.ptr[0] == '-' ? 1 : 0;
    whole = digits_at(number, position);
    if (whole == 0 || whole > WHOLE_DIGITS_MAX) return false;
    if (position + whole < number.len && !fraction_micro(number, position + whole, &micro)) return false;
    *cents = rounded_cents(position == 1, digits_value(number.ptr + position, whole), micro);
    return true;
}

static bool two_digits(const char *text, int32_t most, int32_t *value) {
    if (!is_digit(text[0]) || !is_digit(text[1])) return false;
    *value = (text[0] - '0') * 10 + (text[1] - '0');
    return *value <= most;
}

static bool clock_text(const char *text, int32_t *second) {
    int32_t hour, minute, seconds;
    if (text[2] != ':' || text[5] != ':') return false;
    if (!two_digits(text, 23, &hour) || !two_digits(text + 3, 59, &minute)) return false;
    if (!two_digits(text + 6, 59, &seconds)) return false;
    *second = hour * SECONDS_PER_HOUR + minute * SECONDS_PER_MINUTE + seconds;
    return true;
}

static bool zone_text(core_str_t zone, int32_t *offset) {
    int32_t hours, minutes;
    if (zone.len == 1 && zone.ptr[0] == 'Z') {
        *offset = 0;
        return true;
    }
    if (zone.len != ZONE_BYTES || (zone.ptr[0] != '+' && zone.ptr[0] != '-') || zone.ptr[3] != ':') return false;
    if (!two_digits(zone.ptr + 1, 23, &hours) || !two_digits(zone.ptr + 4, 59, &minutes)) return false;
    *offset = hours * SECONDS_PER_HOUR + minutes * SECONDS_PER_MINUTE;
    if (zone.ptr[0] == '-') *offset = -*offset;
    return true;
}

static size_t fraction_end(core_str_t text, size_t position) {
    size_t count;
    if (position >= text.len || text.ptr[position] != '.') return position;
    count = digits_at(text, position + 1);
    if (count == 0 || count > TIME_FRACTION_MAX) return 0;
    return position + 1 + count;
}

static bool local_seconds(core_str_t text, int64_t *seconds) {
    core_str_t day_text = {text.ptr, DATE_BYTES};
    int32_t day, second;
    if (text.ptr[DATE_BYTES] != 'T' || !eutime_day_from_text(day_text, &day)) return false;
    if (!clock_text(text.ptr + CLOCK_AT, &second)) return false;
    *seconds = (int64_t)day * SECONDS_PER_DAY + second;
    return true;
}

bool viva_parse_time_utc(core_str_t text, int64_t *utc) {
    int32_t offset;
    size_t zone_at;
    int64_t value;
    if (text.ptr == NULL || text.len < LOCAL_TEXT_BYTES + 1 || !local_seconds(text, &value)) return false;
    zone_at = fraction_end(text, LOCAL_TEXT_BYTES);
    if (zone_at == 0 || !zone_text((core_str_t){text.ptr + zone_at, text.len - zone_at}, &offset)) return false;
    value -= offset;
    if (value <= 0) return false;
    *utc = value;
    return true;
}

static bool is_letter(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
}

uint8_t viva_parse_status_code(core_str_t status_id) {
    static const char letters[] = "FEARX";
    const char *found;
    if (status_id.ptr == NULL || status_id.len == 0) return 0;
    if (status_id.ptr[0] == 'M' && (status_id.len == 1 || (status_id.len == 2 && is_letter(status_id.ptr[1])))) {
        return BANK_SALE_DISPUTED;
    }
    if (status_id.len != 1 || status_id.ptr[0] == '\0') return BANK_SALE_OTHER;
    found = strchr(letters, status_id.ptr[0]);
    return found == NULL ? BANK_SALE_OTHER : (uint8_t)(BANK_SALE_FINISHED + (found - letters));
}

size_t viva_parse_cut_text(core_str_t text, size_t cap) {
    size_t position;
    if (text.ptr == NULL) return 0;
    if (text.len <= cap) return text.len;
    position = cap;
    while (position > 0 && ((unsigned char)text.ptr[position] & 0xC0u) == 0x80u) position--;
    return position;
}

size_t viva_parse_clean_copy(core_str_t text, char *out, size_t cap, bool *cut) {
    size_t keep = viva_parse_cut_text(text, cap);
    memset(out, 0, cap);
    for (size_t place = 0; place < keep; place++) {
        unsigned char byte = (unsigned char)text.ptr[place];
        out[place] = byte < 0x20 || byte == 0x7F ? ' ' : (char)byte;
    }
    *cut = keep < text.len;
    return keep;
}
