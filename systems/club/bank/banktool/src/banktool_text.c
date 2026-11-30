#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/banktool/src/banktool_internal.h"

enum {
    SECONDS_PER_DAY = 86400,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_MINUTE = 60,
    FIRST_SHOWN_DAY = 0,
    LAST_SHOWN_DAY = 84005,
    DAYS_PER_WEEK = 7,
    SHORT_WEEKDAY = 3,
    BYTE_FIRST_PRINTABLE = 0x20,
    BYTE_DELETE = 0x7F
};

static const char *const weekday_names[DAYS_PER_WEEK] = {"Thursday", "Friday",  "Saturday", "Sunday",
                                                         "Monday",   "Tuesday", "Wednesday"};

void banktool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void banktool_put_str(core_buf_t *text, core_str_t value) {
    core_buf_put_str(text, value);
}

void banktool_put_u64(core_buf_t *text, uint64_t value) {
    core_buf_put_u64(text, value);
}

void banktool_put_line(core_buf_t *text, const char *line) {
    banktool_put(text, line);
    core_buf_put_char(text, '\n');
}

bool banktool_fail(core_buf_t *text, const char *message) {
    banktool_put_line(text, message);
    return false;
}

void banktool_put_count(core_buf_t *text, uint64_t count, banktool_noun_t noun) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    banktool_put(text, count == 1u ? noun.one : noun.many);
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static void put_two_digits(core_buf_t *text, uint64_t value) {
    core_buf_put_char(text, (char)('0' + (value / 10u) % 10u));
    core_buf_put_char(text, (char)('0' + value % 10u));
}

static void put_magnitude(core_buf_t *text, uint64_t cents) {
    core_buf_put_u64(text, cents / BANKTOOL_CENTS_PER_EURO);
    core_buf_put_char(text, '.');
    put_two_digits(text, cents % BANKTOOL_CENTS_PER_EURO);
}

void banktool_put_amount(core_buf_t *text, int64_t cents) {
    if (cents < 0) core_buf_put_char(text, '-');
    put_magnitude(text, magnitude(cents));
}

void banktool_put_cents(core_buf_t *text, int64_t cents) {
    banktool_put_amount(text, cents);
    banktool_put(text, " EUR");
}

void banktool_put_signed_cents(core_buf_t *text, int64_t cents) {
    core_buf_put_char(text, cents < 0 ? '-' : '+');
    put_magnitude(text, magnitude(cents));
    banktool_put(text, " EUR");
}

static int32_t shown_day(int64_t day) {
    if (day < FIRST_SHOWN_DAY) return FIRST_SHOWN_DAY;
    return day > LAST_SHOWN_DAY ? LAST_SHOWN_DAY : (int32_t)day;
}

void banktool_put_date(core_buf_t *text, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(shown_day(day), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void banktool_put_weekday(core_buf_t *text, int32_t night, bool full_name) {
    const char *name = weekday_names[((night % DAYS_PER_WEEK) + DAYS_PER_WEEK) % DAYS_PER_WEEK];
    core_buf_put(text, name, full_name ? strlen(name) : SHORT_WEEKDAY);
}

void banktool_put_night(core_buf_t *text, int32_t night) {
    banktool_put_date(text, night);
    banktool_put(text, " (");
    banktool_put_weekday(text, night, true);
    core_buf_put_char(text, ')');
}

void banktool_put_time(core_buf_t *text, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : utc;
    int32_t day;
    int64_t second;
    if (clamped > (int64_t)LAST_SHOWN_DAY * SECONDS_PER_DAY) clamped = (int64_t)LAST_SHOWN_DAY * SECONDS_PER_DAY;
    day = eutime_local_day(clamped, CLUB_UTC_OFFSET_S);
    second = clamped + eutime_offset_s(clamped, CLUB_UTC_OFFSET_S) - (int64_t)day * SECONDS_PER_DAY;
    banktool_put_date(text, day);
    core_buf_put_char(text, ' ');
    put_two_digits(text, (uint64_t)(second / SECONDS_PER_HOUR));
    core_buf_put_char(text, ':');
    put_two_digits(text, (uint64_t)((second % SECONDS_PER_HOUR) / SECONDS_PER_MINUTE));
}

void banktool_put_person(core_buf_t *text, const banktool_run_t *run, uint32_t person) {
    core_str_t name;
    if (person == 0) {
        banktool_put(text, "nobody");
        return;
    }
    name = people_name(run->people, person);
    if (name.len > 0) {
        core_buf_put_str(text, name);
        return;
    }
    banktool_put(text, "person ");
    core_buf_put_u64(text, person);
}

static bool continues_character(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

static char shown_byte(char byte) {
    unsigned char value = (unsigned char)byte;
    return value < BYTE_FIRST_PRINTABLE || value == BYTE_DELETE ? '?' : byte;
}

void banktool_put_arg_name(core_buf_t *text, core_str_t name) {
    size_t shown = name.len, position;
    if (shown > BANKTOOL_ARG_NAME_SHOWN) {
        shown = BANKTOOL_ARG_NAME_SHOWN;
        while (shown > 0 && continues_character(name.ptr[shown])) shown--;
    }
    for (position = 0; position < shown; position++) core_buf_put_char(text, shown_byte(name.ptr[position]));
}

void banktool_put_uuid(core_buf_t *text, const uint8_t uuid_bytes[CLUB_ID_BYTES]) {
    char uuid[BANKTOOL_ID_TEXT_BYTES];
    size_t written = club_id_to_uuid_text(uuid_bytes, uuid, sizeof uuid);
    core_buf_put(text, uuid, written);
}

void banktool_put_account(core_buf_t *text, const uint8_t account[CLUB_ID_BYTES]) {
    char shown[BANKTOOL_ID_TEXT_BYTES];
    size_t written = wallet_id_to_text(account, shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void banktool_put_ids(core_buf_t *text, const uint32_t *ids, size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (position > 0) banktool_put(text, ", ");
        core_buf_put_u64(text, ids[position]);
    }
}

void banktool_put_not_shown(core_buf_t *text, size_t not_shown, size_t next_offset) {
    core_buf_put_u64(text, not_shown);
    banktool_put(text, " more not shown; call again with offset ");
    core_buf_put_u64(text, next_offset);
    banktool_put_line(text, ".");
}

size_t banktool_limit(size_t start) {
    return start + BANKTOOL_TEXT_BUDGET - BANKTOOL_NOT_SHOWN_RESERVE;
}
