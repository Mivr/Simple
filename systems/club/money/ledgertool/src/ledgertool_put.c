#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

enum {
    SECONDS_PER_DAY = 86400,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_MINUTE = 60,
    FIRST_DAY = 0,
    LAST_DAY = 84005,
    DAYS_PER_WEEK = 7,
    WEEKDAY_LETTERS = 3
};

static const char weekday_names[DAYS_PER_WEEK][WEEKDAY_LETTERS + 1] = {"Thu", "Fri", "Sat", "Sun",
                                                                       "Mon", "Tue", "Wed"};

void ledgertool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void ledgertool_put_str(core_buf_t *text, core_str_t value) {
    core_buf_put_str(text, value);
}

void ledgertool_put_u64(core_buf_t *text, uint64_t value) {
    core_buf_put_u64(text, value);
}

void ledgertool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    ledgertool_put(text, count == 1u ? one : many);
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static void put_two_digits(core_buf_t *text, uint64_t value) {
    core_buf_put_char(text, (char)('0' + (value / 10u) % 10u));
    core_buf_put_char(text, (char)('0' + value % 10u));
}

static void put_magnitude_cents(core_buf_t *text, uint64_t cents) {
    core_buf_put_u64(text, cents / LEDGERTOOL_CENTS_PER_EURO);
    core_buf_put_char(text, '.');
    put_two_digits(text, cents % LEDGERTOOL_CENTS_PER_EURO);
}

void ledgertool_put_cents(core_buf_t *text, int64_t cents) {
    if (cents < 0) core_buf_put_char(text, '-');
    put_magnitude_cents(text, magnitude(cents));
}

void ledgertool_put_signed_cents(core_buf_t *text, int64_t cents) {
    core_buf_put_char(text, cents < 0 ? '-' : '+');
    put_magnitude_cents(text, magnitude(cents));
}

static int32_t clamped_day(int32_t day) {
    if (day < FIRST_DAY) return FIRST_DAY;
    return day > LAST_DAY ? LAST_DAY : day;
}

void ledgertool_put_date(core_buf_t *text, int32_t night) {
    char day[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(clamped_day(night), day, sizeof day);
    core_buf_put(text, day, written);
}

void ledgertool_put_weekday(core_buf_t *text, int32_t night) {
    core_buf_put(text, weekday_names[((night % DAYS_PER_WEEK) + DAYS_PER_WEEK) % DAYS_PER_WEEK], WEEKDAY_LETTERS);
}

void ledgertool_put_local_time(core_buf_t *text, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : utc;
    int32_t day;
    int64_t second;
    if (clamped > (int64_t)LAST_DAY * SECONDS_PER_DAY) clamped = (int64_t)LAST_DAY * SECONDS_PER_DAY;
    day = eutime_local_day(clamped, CLUB_UTC_OFFSET_S);
    second = clamped + eutime_offset_s(clamped, CLUB_UTC_OFFSET_S) - (int64_t)day * SECONDS_PER_DAY;
    ledgertool_put_date(text, day);
    core_buf_put_char(text, ' ');
    put_two_digits(text, (uint64_t)(second / SECONDS_PER_HOUR));
    core_buf_put_char(text, ':');
    put_two_digits(text, (uint64_t)((second % SECONDS_PER_HOUR) / SECONDS_PER_MINUTE));
}

static bool continues_character(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

void ledgertool_put_arg_name(core_buf_t *text, core_str_t name) {
    size_t shown = name.len;
    if (shown > LEDGERTOOL_ARG_NAME_SHOWN) {
        shown = LEDGERTOOL_ARG_NAME_SHOWN;
        while (shown > 0 && continues_character(name.ptr[shown])) shown--;
    }
    core_buf_put(text, name.ptr, shown);
}

void ledgertool_put_line(core_buf_t *text, const char *line) {
    ledgertool_put(text, line);
    core_buf_put_char(text, '\n');
}

bool ledgertool_fail(core_buf_t *text, const char *message) {
    ledgertool_put_line(text, message);
    return false;
}

void ledgertool_put_person(core_buf_t *text, const ledgertool_ctx_t *ctx, uint32_t person) {
    core_str_t name = people_name(ctx->people, person);
    if (name.len > 0) {
        core_buf_put_str(text, name);
        return;
    }
    ledgertool_put(text, "person ");
    core_buf_put_u64(text, person);
}

void ledgertool_put_verdict(core_buf_t *text, int64_t difference) {
    uint64_t size = magnitude(difference);
    if (size == 0) {
        ledgertool_put(text, "exact");
    } else if (size <= LEDGERTOOL_TILL_CHANGE_CENTS) {
        ledgertool_put(text, "within ");
        ledgertool_put_cents(text, LEDGERTOOL_TILL_CHANGE_CENTS);
        ledgertool_put(text, ": till change");
    } else if (size <= LEDGERTOOL_RECHECK_CENTS) {
        ledgertool_put_cents(text, LEDGERTOOL_TILL_CHANGE_CENTS);
        ledgertool_put(text, " to ");
        ledgertool_put_cents(text, LEDGERTOOL_RECHECK_CENTS);
        ledgertool_put(text, ": recheck the payouts and storno receipts");
    } else {
        ledgertool_put(text, "over ");
        ledgertool_put_cents(text, LEDGERTOOL_RECHECK_CENTS);
        ledgertool_put(text, ": a real gap, walk the cash path");
    }
}

void ledgertool_put_direction(core_buf_t *text, uint8_t direction) {
    ledgertool_put(text, direction == LEDGER_OUT ? "out" : "in");
}

void ledgertool_put_not_shown(core_buf_t *text, size_t not_shown, size_t next_offset, ledgertool_noun_t noun) {
    core_buf_put_u64(text, not_shown);
    ledgertool_put(text, " more ");
    ledgertool_put(text, not_shown == 1u ? noun.one : noun.many);
    ledgertool_put(text, " not shown; call again with offset ");
    core_buf_put_u64(text, next_offset);
    ledgertool_put(text, " to see them.\n");
}
