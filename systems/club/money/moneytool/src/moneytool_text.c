#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/moneytool/src/moneytool_impl.h"

enum { SECONDS_PER_DAY = 86400, SECONDS_PER_HOUR = 3600, SECONDS_PER_MINUTE = 60, LAST_DAY = 84005 };

static const char *const weekday_names[7] = {"Thursday", "Friday", "Saturday", "Sunday",
                                             "Monday",   "Tuesday", "Wednesday"};

void moneytool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void moneytool_put_u64(core_buf_t *text, uint64_t value) {
    core_buf_put_u64(text, value);
}

void moneytool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(text, count);
    moneytool_put(text, " ");
    moneytool_put(text, count == 1u ? one : many);
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static void put_two_digits(core_buf_t *text, uint64_t value) {
    core_buf_put_char(text, (char)('0' + (value / 10u) % 10u));
    core_buf_put_char(text, (char)('0' + value % 10u));
}

static void put_magnitude_cents(core_buf_t *text, uint64_t cents) {
    core_buf_put_u64(text, cents / 100u);
    core_buf_put_char(text, '.');
    put_two_digits(text, cents % 100u);
}

void moneytool_put_cents(core_buf_t *text, int64_t cents) {
    if (cents < 0) core_buf_put_char(text, '-');
    put_magnitude_cents(text, magnitude(cents));
}

void moneytool_put_signed_cents(core_buf_t *text, int64_t cents) {
    core_buf_put_char(text, cents < 0 ? '-' : '+');
    put_magnitude_cents(text, magnitude(cents));
}

static uint64_t rounded_tenths(uint64_t part, uint64_t whole) {
    uint64_t quotient = part / whole;
    uint64_t rest = part % whole;
    uint64_t tenths;
    if (quotient > UINT64_MAX / 1000u) return UINT64_MAX / 100u;
    tenths = quotient * 1000u + (rest * 1000u) / whole;
    if (((rest * 1000u) % whole) * 2u >= whole) tenths++;
    return tenths;
}

void moneytool_put_percent(core_buf_t *text, int64_t difference, int64_t expected) {
    uint64_t tenths;
    if (expected <= 0) {
        moneytool_put(text, "n/a");
        return;
    }
    tenths = rounded_tenths(magnitude(difference), (uint64_t)expected);
    core_buf_put_char(text, difference < 0 ? '-' : '+');
    core_buf_put_u64(text, tenths / 10u);
    core_buf_put_char(text, '.');
    core_buf_put_char(text, (char)('0' + tenths % 10u));
    core_buf_put_char(text, '%');
}

void moneytool_put_date(core_buf_t *text, int32_t night) {
    char day[EUTIME_DAY_TEXT_BYTES];
    size_t n = eutime_day_to_text(night, day, sizeof day);
    core_buf_put(text, day, n);
}

void moneytool_put_weekday(core_buf_t *text, int32_t night, bool full_name) {
    const char *name = weekday_names[((night % 7) + 7) % 7];
    core_buf_put(text, name, full_name ? strlen(name) : 3u);
}

void moneytool_put_local_time(core_buf_t *text, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : utc;
    int32_t day;
    int64_t second;
    if (clamped > (int64_t)LAST_DAY * SECONDS_PER_DAY) clamped = (int64_t)LAST_DAY * SECONDS_PER_DAY;
    day = eutime_local_day(clamped, CLUB_UTC_OFFSET_S);
    second = clamped + eutime_offset_s(clamped, CLUB_UTC_OFFSET_S) - (int64_t)day * SECONDS_PER_DAY;
    moneytool_put_date(text, day);
    core_buf_put_char(text, ' ');
    put_two_digits(text, (uint64_t)(second / SECONDS_PER_HOUR));
    core_buf_put_char(text, ':');
    put_two_digits(text, (uint64_t)((second % SECONDS_PER_HOUR) / SECONDS_PER_MINUTE));
}

void moneytool_put_uuid(core_buf_t *text, const uint8_t id[16]) {
    char uuid[MONEYTOOL_UUID_TEXT_CAP];
    size_t n = club_id_to_uuid_text(id, uuid, sizeof uuid);
    core_buf_put(text, uuid, n);
}

void moneytool_put_event_name(core_buf_t *text, const cal_entry_t *event) {
    const char *end = memchr(event->name, 0, sizeof event->name);
    size_t n = end == NULL ? sizeof event->name : (size_t)(end - event->name);
    if (n == 0) {
        moneytool_put(text, "(no name)");
        return;
    }
    core_buf_put(text, event->name, n);
}

static bool continues_character(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

void moneytool_put_arg_name(core_buf_t *text, core_str_t name) {
    size_t n = name.len;
    if (n > MONEYTOOL_ARG_NAME_SHOWN) {
        n = MONEYTOOL_ARG_NAME_SHOWN;
        while (n > 0 && continues_character(name.ptr[n])) n--;
    }
    core_buf_put(text, name.ptr, n);
}
