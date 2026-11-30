#include "lib/fmt/eutime/eutime.h"
#include "systems/club/notify/alerttool/src/alerttool_internal.h"

enum {
    SECONDS_PER_DAY = 86400,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_MINUTE = 60,
    FIRST_SHOWN_DAY = 0,
    LAST_SHOWN_DAY = 84005,
    BYTE_FIRST_PRINTABLE = 0x20,
    BYTE_DELETE = 0x7F
};

void alerttool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void alerttool_put_str(core_buf_t *text, core_str_t value) {
    core_buf_put_str(text, value);
}

void alerttool_put_u64(core_buf_t *text, uint64_t value) {
    core_buf_put_u64(text, value);
}

void alerttool_put_line(core_buf_t *text, const char *line) {
    alerttool_put(text, line);
    core_buf_put_char(text, '\n');
}

bool alerttool_fail(core_buf_t *text, const char *message) {
    alerttool_put_line(text, message);
    return false;
}

void alerttool_put_count(core_buf_t *text, uint64_t count, alerttool_noun_t noun) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    alerttool_put(text, count == 1u ? noun.one : noun.many);
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static void put_two_digits(core_buf_t *text, uint64_t value) {
    core_buf_put_char(text, (char)('0' + (value / 10u) % 10u));
    core_buf_put_char(text, (char)('0' + value % 10u));
}

void alerttool_put_cents(core_buf_t *text, int64_t cents) {
    uint64_t size = magnitude(cents);
    if (cents < 0) core_buf_put_char(text, '-');
    core_buf_put_u64(text, size / ALERTTOOL_CENTS_PER_EURO);
    core_buf_put_char(text, '.');
    put_two_digits(text, size % ALERTTOOL_CENTS_PER_EURO);
    alerttool_put(text, " EUR");
}

static int32_t shown_day(int64_t day) {
    if (day < FIRST_SHOWN_DAY) return FIRST_SHOWN_DAY;
    return day > LAST_SHOWN_DAY ? LAST_SHOWN_DAY : (int32_t)day;
}

void alerttool_put_date(core_buf_t *text, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(shown_day(day), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void alerttool_put_time(core_buf_t *text, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : utc;
    int32_t day;
    int64_t second;
    if (clamped > (int64_t)LAST_SHOWN_DAY * SECONDS_PER_DAY) clamped = (int64_t)LAST_SHOWN_DAY * SECONDS_PER_DAY;
    day = eutime_local_day(clamped, CLUB_UTC_OFFSET_S);
    second = clamped + eutime_offset_s(clamped, CLUB_UTC_OFFSET_S) - (int64_t)day * SECONDS_PER_DAY;
    alerttool_put_date(text, day);
    core_buf_put_char(text, ' ');
    put_two_digits(text, (uint64_t)(second / SECONDS_PER_HOUR));
    core_buf_put_char(text, ':');
    put_two_digits(text, (uint64_t)((second % SECONDS_PER_HOUR) / SECONDS_PER_MINUTE));
}

void alerttool_put_person(core_buf_t *text, const alerttool_ctx_t *ctx, uint32_t person) {
    core_str_t name = people_name(ctx->people, person);
    if (name.len > 0) {
        core_buf_put_str(text, name);
        return;
    }
    alerttool_put(text, "person ");
    core_buf_put_u64(text, person);
}

static bool continues_character(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

static char shown_byte(char byte) {
    unsigned char value = (unsigned char)byte;
    return value < BYTE_FIRST_PRINTABLE || value == BYTE_DELETE ? '?' : byte;
}

void alerttool_put_arg_name(core_buf_t *text, core_str_t name) {
    size_t shown = name.len, at;
    if (shown > ALERTTOOL_ARG_NAME_SHOWN) {
        shown = ALERTTOOL_ARG_NAME_SHOWN;
        while (shown > 0 && continues_character(name.ptr[shown])) shown--;
    }
    for (at = 0; at < shown; at++) core_buf_put_char(text, shown_byte(name.ptr[at]));
}
