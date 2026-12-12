#include "tools/parity/settle/settle.h"

#include "lib/base/core/parse.h"
#include "tools/parity/settle/src/settle_internal.h"

enum {
    SECONDS_DIGITS = 10,
    MILLIS_DIGITS = 13,
    MICROS_DIGITS = 16,
    MILLIS = 1000,
    MICROS = 1000000,
    YEAR_DIGITS = 4,
    PART_DIGITS = 2,
    YEAR_MOST = 9999,
    MONTHS = 12,
    MONTH_DAYS = 31,
    HOUR_MOST = 23,
    MINUTE_MOST = 59,
    SECOND_MOST = 60,
    MINUTE_SECONDS = 60,
    HOUR_SECONDS = 3600,
    DAY_SECONDS = 86400,
    ERA_YEARS = 400,
    ERA_DAYS = 146097,
    YEAR_DAYS = 365,
    LEAP_YEARS = 4,
    CENTURY_YEARS = 100,
    MONTH_SPAN = 153,
    MONTH_PARTS = 5,
    MONTH_ROUND = 2,
    FEBRUARY = 2,
    MARCH_BACK = 3,
    MARCH_FORWARD = 9,
    EPOCH_DAYS = 719468
};

typedef struct civil {
    int64_t year;
    int64_t month;
    int64_t day;
    int64_t hour;
    int64_t minute;
    int64_t second;
} civil;

typedef struct offset_state {
    int64_t offset_us;
    bool shifted;
} offset_state;

static bool is_digit(char letter) {
    return letter >= '0' && letter <= '9';
}

core_str_t settle_take_run(settle_cursor *walk, bool digits) {
    size_t begin = walk->index;
    while (walk->index < walk->text.len && is_digit(walk->text.ptr[walk->index]) == digits) walk->index++;
    return (core_str_t){walk->text.ptr + begin, walk->index - begin};
}

uint64_t settle_unit_of(size_t digits) {
    if (digits == SECONDS_DIGITS) return 1u;
    if (digits == MILLIS_DIGITS) return MILLIS;
    return digits == MICROS_DIGITS ? MICROS : 0u;
}

static bool take_mark(settle_cursor *walk, const char *mark) {
    core_str_t want = core_str_from_cstr(mark);
    core_str_t rest = {walk->text.ptr + walk->index, walk->text.len - walk->index};
    if (!core_str_starts_with(rest, want)) return false;
    walk->index += want.len;
    return true;
}

static bool take_part(settle_cursor *walk, size_t width, int64_t most, int64_t *value) {
    uint64_t parsed = 0;
    core_str_t part;
    if (walk->text.len - walk->index < width) return false;
    part = (core_str_t){walk->text.ptr + walk->index, width};
    if (settle_take_run(&(settle_cursor){part, 0}, true).len != width) return false;
    if (!core_parse_u64(part, &parsed) || parsed > (uint64_t)most) return false;
    walk->index += width;
    *value = (int64_t)parsed;
    return true;
}

static bool take_time_mark(settle_cursor *walk) {
    return take_mark(walk, ":") || take_mark(walk, "%3A");
}

static bool take_date_mark(settle_cursor *walk) {
    return take_mark(walk, "T") || take_mark(walk, " ") || take_mark(walk, "%20");
}

static bool take_date(settle_cursor *walk, civil *when) {
    return take_part(walk, YEAR_DIGITS, YEAR_MOST, &when->year) && take_mark(walk, "-") &&
           take_part(walk, PART_DIGITS, MONTHS, &when->month) && take_mark(walk, "-") &&
           take_part(walk, PART_DIGITS, MONTH_DAYS, &when->day) && when->month > 0 && when->day > 0;
}

static bool take_clock(settle_cursor *walk, civil *when) {
    return take_part(walk, PART_DIGITS, HOUR_MOST, &when->hour) && take_time_mark(walk) &&
           take_part(walk, PART_DIGITS, MINUTE_MOST, &when->minute) && take_time_mark(walk) &&
           take_part(walk, PART_DIGITS, SECOND_MOST, &when->second);
}

static bool seconds_follow(const settle_cursor *walk) {
    settle_cursor probe = *walk;
    int64_t second = 0;
    if (probe.index < probe.text.len && is_digit(probe.text.ptr[probe.index])) return true;
    return take_time_mark(&probe) && take_part(&probe, PART_DIGITS, SECOND_MOST, &second);
}

static int64_t civil_days(const civil *when) {
    int64_t year = when->month <= FEBRUARY ? when->year - 1 : when->year;
    int64_t month = when->month > FEBRUARY ? when->month - MARCH_BACK : when->month + MARCH_FORWARD;
    int64_t era = year / ERA_YEARS;
    int64_t of_era = year - era * ERA_YEARS;
    int64_t of_year = (MONTH_SPAN * month + MONTH_ROUND) / MONTH_PARTS + when->day - 1;
    int64_t era_days = of_era * YEAR_DAYS + of_era / LEAP_YEARS - of_era / CENTURY_YEARS + of_year;
    return era * ERA_DAYS + era_days - EPOCH_DAYS;
}

bool settle_datetime(settle_cursor *walk, int64_t *seconds) {
    settle_cursor probe = *walk;
    civil when = {0, 0, 0, 0, 0, 0};
    if (!take_date(&probe, &when) || !take_date_mark(&probe) || !take_clock(&probe, &when)) return false;
    *seconds = civil_days(&when) * DAY_SECONDS + when.hour * HOUR_SECONDS + when.minute * MINUTE_SECONDS + when.second;
    *walk = probe;
    return true;
}

bool settle_minute(settle_cursor *walk, int64_t *seconds) {
    settle_cursor probe = *walk;
    civil when = {0, 0, 0, 0, 0, 0};
    if (!take_date(&probe, &when) || !take_date_mark(&probe) || !take_part(&probe, PART_DIGITS, HOUR_MOST, &when.hour)) return false;
    if (!take_time_mark(&probe) || !take_part(&probe, PART_DIGITS, MINUTE_MOST, &when.minute) || seconds_follow(&probe)) return false;
    *seconds = civil_days(&when) * DAY_SECONDS + when.hour * HOUR_SECONDS + when.minute * MINUTE_SECONDS;
    *walk = probe;
    return true;
}

static bool fold(offset_state *state, int64_t delta_us) {
    if (delta_us == 0) return true;
    if (state->shifted && state->offset_us != delta_us) return false;
    state->offset_us = delta_us;
    state->shifted = true;
    return true;
}

static bool epoch_delta(core_str_t old_run, core_str_t new_run, int64_t *delta_us) {
    uint64_t unit = settle_unit_of(old_run.len);
    uint64_t old_value = 0;
    uint64_t new_value = 0;
    *delta_us = 0;
    if (core_str_eq(old_run, new_run)) return true;
    if (unit == 0 || new_run.len != old_run.len || !core_parse_u64(old_run, &old_value)) return false;
    if (!core_parse_u64(new_run, &new_value)) return false;
    *delta_us = ((int64_t)new_value - (int64_t)old_value) * (int64_t)(MICROS / unit);
    return true;
}

static bool same_skeleton(core_str_t old_span, core_str_t new_span) {
    if (old_span.len != new_span.len) return false;
    for (size_t index = 0; index < old_span.len; index++) {
        bool digit = is_digit(old_span.ptr[index]);
        if (digit != is_digit(new_span.ptr[index]) || (!digit && old_span.ptr[index] != new_span.ptr[index])) return false;
    }
    return true;
}

static core_str_t span_of(const settle_cursor *from, const settle_cursor *until) {
    return (core_str_t){from->text.ptr + from->index, until->index - from->index};
}

static bool both_datetimes(settle_cursor *old_walk, settle_cursor *new_walk, offset_state *state, bool *taken) {
    settle_cursor old_probe = *old_walk;
    settle_cursor new_probe = *new_walk;
    int64_t old_seconds = 0;
    int64_t new_seconds = 0;
    bool old_found = settle_datetime(&old_probe, &old_seconds);
    bool new_found = settle_datetime(&new_probe, &new_seconds);
    *taken = old_found || new_found;
    if (old_found != new_found) return false;
    if (!old_found) return true;
    if (!same_skeleton(span_of(old_walk, &old_probe), span_of(new_walk, &new_probe))) return false;
    *old_walk = old_probe;
    *new_walk = new_probe;
    return fold(state, (new_seconds - old_seconds) * MICROS);
}

static bool step_digits(settle_cursor *old_walk, settle_cursor *new_walk, offset_state *state) {
    bool taken = false;
    int64_t delta_us = 0;
    if (!both_datetimes(old_walk, new_walk, state, &taken)) return false;
    if (taken) return true;
    if (!epoch_delta(settle_take_run(old_walk, true), settle_take_run(new_walk, true), &delta_us)) return false;
    return fold(state, delta_us);
}

settle_shift settle_offset(core_str_t old_line, core_str_t new_line, int64_t *offset_us) {
    settle_cursor old_walk = {old_line, 0};
    settle_cursor new_walk = {new_line, 0};
    offset_state state = {0, false};
    if (offset_us == NULL) return SETTLE_OTHER;
    for (;;) {
        if (!core_str_eq(settle_take_run(&old_walk, false), settle_take_run(&new_walk, false))) return SETTLE_OTHER;
        if (old_walk.index >= old_line.len || new_walk.index >= new_line.len) break;
        if (!step_digits(&old_walk, &new_walk, &state)) return SETTLE_OTHER;
    }
    if (old_walk.index < old_line.len || new_walk.index < new_line.len) return SETTLE_OTHER;
    *offset_us = state.offset_us;
    return state.shifted ? SETTLE_SHIFTED : SETTLE_SAME;
}
