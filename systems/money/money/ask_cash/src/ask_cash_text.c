#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

enum {
    ASK_CASH_FIRST_DAY = 0,
    ASK_CASH_LAST_DAY = 84005,
    ASK_CASH_DAY_SECONDS = 86400,
    ASK_CASH_HOUR_SECONDS = 3600,
    ASK_CASH_MINUTE_SECONDS = 60,
    ASK_CASH_CENTS_PER_EURO = 100,
    ASK_CASH_DECIMAL = 10
};

void ask_cash_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

static int32_t ask_cash_clamped_day(int32_t day) {
    if (day < ASK_CASH_FIRST_DAY) return ASK_CASH_FIRST_DAY;
    return day > ASK_CASH_LAST_DAY ? ASK_CASH_LAST_DAY : day;
}

void ask_cash_put_date(core_buf_t *text, int32_t night) {
    char day[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(ask_cash_clamped_day(night), day, sizeof day);
    core_buf_put(text, day, written);
}

static void ask_cash_put_two_digits(core_buf_t *text, uint64_t value) {
    core_buf_put_char(text, (char)('0' + (value / ASK_CASH_DECIMAL) % ASK_CASH_DECIMAL));
    core_buf_put_char(text, (char)('0' + value % ASK_CASH_DECIMAL));
}

void ask_cash_put_cents(core_buf_t *text, int64_t cents) {
    uint64_t magnitude = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    if (cents < 0) core_buf_put_char(text, '-');
    core_buf_put_u64(text, magnitude / ASK_CASH_CENTS_PER_EURO);
    core_buf_put_char(text, '.');
    ask_cash_put_two_digits(text, magnitude % ASK_CASH_CENTS_PER_EURO);
}

void ask_cash_put_local_time(core_buf_t *text, int64_t utc) {
    int64_t last = (int64_t)ASK_CASH_LAST_DAY * ASK_CASH_DAY_SECONDS;
    int64_t clamped = utc < 0 ? 0 : (utc > last ? last : utc);
    int32_t day = eutime_local_day(clamped, ASK_CASH_UTC_OFFSET_S);
    int64_t second = clamped + eutime_offset_s(clamped, ASK_CASH_UTC_OFFSET_S) - (int64_t)day * ASK_CASH_DAY_SECONDS;
    ask_cash_put_date(text, day);
    core_buf_put_char(text, ' ');
    ask_cash_put_two_digits(text, (uint64_t)(second / ASK_CASH_HOUR_SECONDS));
    core_buf_put_char(text, ':');
    ask_cash_put_two_digits(text, (uint64_t)((second % ASK_CASH_HOUR_SECONDS) / ASK_CASH_MINUTE_SECONDS));
}

void ask_cash_put_late(ask_cash_run *run) {
    core_buf_t line;
    (void)core_buf_init(&line, run->late, sizeof run->late);
    ask_cash_put(&line, "date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, ");
    ask_cash_put_date(&line, run->tonight);
    ask_cash_put(&line, ".");
}

void ask_cash_fail_line(const ask_cash_run *run, core_buf_t *line) {
    args_fail(run->reader, core_buf_cstr(line));
}

int32_t ask_cash_listing_night(int32_t night) {
    if (night < MONEY_NIGHT_MIN) return MONEY_NIGHT_MIN;
    return night > MONEY_NIGHT_MAX ? MONEY_NIGHT_MAX : night;
}
