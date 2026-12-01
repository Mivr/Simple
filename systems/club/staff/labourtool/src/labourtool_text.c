#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_internal.h"

enum {
    MONTH_TEXT_BYTES = 8,
    FIRST_SHOWN_DAY = 0,
    LAST_SHOWN_DAY = 84005,
    BYTE_FIRST_PRINTABLE = 0x20,
    BYTE_DELETE = 0x7F,
    MINUTES_PER_HOUR = 60,
    HOURS_PER_DAY = 24,
    TENS = 10
};

static const char *const short_days[LABOURTOOL_WEEK_DAYS] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const long_days[LABOURTOOL_WEEK_DAYS] = {"Monday", "Tuesday",  "Wednesday", "Thursday",
                                                            "Friday", "Saturday", "Sunday"};

void labourtool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void labourtool_put_line(core_buf_t *text, const char *line) {
    labourtool_put(text, line);
    core_buf_put_char(text, '\n');
}

bool labourtool_fail(core_buf_t *text, const char *message) {
    labourtool_put_line(text, message);
    return false;
}

void labourtool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    labourtool_put(text, count == 1u ? one : many);
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static void put_two_digits(core_buf_t *text, uint64_t value) {
    core_buf_put_char(text, (char)('0' + (value / TENS) % TENS));
    core_buf_put_char(text, (char)('0' + value % TENS));
}

void labourtool_put_hm(core_buf_t *text, int64_t minutes) {
    uint64_t size = magnitude(minutes);
    if (minutes < 0) core_buf_put_char(text, '-');
    core_buf_put_u64(text, size / MINUTES_PER_HOUR);
    core_buf_put_char(text, ':');
    put_two_digits(text, size % MINUTES_PER_HOUR);
}

void labourtool_put_cents(core_buf_t *text, int64_t cents) {
    uint64_t size = magnitude(cents);
    if (cents < 0) core_buf_put_char(text, '-');
    core_buf_put_u64(text, size / LABOURTOOL_CENTS_PER_EURO);
    core_buf_put_char(text, '.');
    put_two_digits(text, size % LABOURTOOL_CENTS_PER_EURO);
}

static int32_t shown_day(int32_t day) {
    if (day < FIRST_SHOWN_DAY) return FIRST_SHOWN_DAY;
    return day > LAST_SHOWN_DAY ? LAST_SHOWN_DAY : day;
}

void labourtool_put_date(core_buf_t *text, int32_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(shown_day(day), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void labourtool_put_month(core_buf_t *text, int32_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t written = eutime_month_to_text(eutime_month_first(shown_day(day)), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

static size_t weekday_index(int32_t day) {
    int32_t weekday = eutime_weekday(day);
    return weekday < 0 || weekday >= LABOURTOOL_WEEK_DAYS ? 0u : (size_t)weekday;
}

void labourtool_put_wkd(core_buf_t *text, int32_t day) {
    labourtool_put(text, short_days[weekday_index(day)]);
}

void labourtool_put_weekday(core_buf_t *text, int32_t day) {
    labourtool_put(text, long_days[weekday_index(day)]);
}

void labourtool_put_clock(core_buf_t *text, int64_t utc) {
    int64_t local = utc + eutime_offset_s(utc, CLUB_UTC_OFFSET_S);
    int64_t second = local % LABOURTOOL_DAY_S;
    if (second < 0) second += LABOURTOOL_DAY_S;
    put_two_digits(text, (uint64_t)(second / LABOURTOOL_HOUR_S));
    core_buf_put_char(text, ':');
    put_two_digits(text, (uint64_t)(second % LABOURTOOL_HOUR_S / LABOURTOOL_MINUTE_S));
}

void labourtool_put_hour_label(core_buf_t *text, uint32_t hour) {
    put_two_digits(text, (hour + LABOURTOOL_FIRST_HOUR) % HOURS_PER_DAY);
    labourtool_put(text, ":00");
}

void labourtool_put_name(core_buf_t *text, const labourtool_run_t *run, uint32_t person) {
    core_str_t name = people_name(run->people, person);
    if (name.len > 0) {
        core_buf_put_str(text, name);
        return;
    }
    labourtool_put(text, "person ");
    core_buf_put_u64(text, person);
}

void labourtool_put_person(core_buf_t *text, const labourtool_run_t *run, uint32_t person) {
    labourtool_put_name(text, run, person);
    labourtool_put(text, " (");
    core_buf_put_u64(text, person);
    core_buf_put_char(text, ')');
}

static size_t name_length(const char *name, size_t cap) {
    size_t length = 0;
    while (length < cap && name[length] != 0) length++;
    return length;
}

void labourtool_put_position(core_buf_t *text, const labourtool_run_t *run, uint8_t position) {
    const shifts_position_t *held = shifts_position(run->shifts, position);
    if (held != NULL) {
        core_buf_put(text, held->name, name_length(held->name, sizeof held->name));
        return;
    }
    labourtool_put(text, "position ");
    core_buf_put_u64(text, position);
}

static bool continues_character(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

static char shown_byte(char byte) {
    unsigned char value = (unsigned char)byte;
    return value < BYTE_FIRST_PRINTABLE || value == BYTE_DELETE ? '?' : byte;
}

void labourtool_put_arg_name(core_buf_t *text, core_str_t name) {
    size_t shown = name.len, position;
    if (shown > LABOURTOOL_ARG_NAME_SHOWN) {
        shown = LABOURTOOL_ARG_NAME_SHOWN;
        while (shown > 0 && continues_character(name.ptr[shown])) shown--;
    }
    for (position = 0; position < shown; position++) core_buf_put_char(text, shown_byte(name.ptr[position]));
}

void labourtool_put_range(core_buf_t *text, const labourtool_range_t *range) {
    labourtool_put_month(text, range->first_month);
    if (range->last_month == range->first_month) return;
    labourtool_put(text, " to ");
    labourtool_put_month(text, range->last_month);
}
