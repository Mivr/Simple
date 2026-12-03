#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

enum { SECONDS_MINUTE = 60, SECONDS_HOUR = 3600, WEEK_DAYS = 7, DAY_TEXT_BYTES = 10, CLOCK_BYTES = 5 };

static const char *const view_cash_write_days[WEEK_DAYS] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};

uint64_t view_cash_write_magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

int64_t view_cash_write_saturating_add(int64_t first, int64_t second) {
    if (second > 0 && first > INT64_MAX - second) return INT64_MAX;
    if (second < 0 && first < INT64_MIN - second) return INT64_MIN;
    return first + second;
}

void view_cash_write_put_number(rows *builder, uint64_t number) {
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, number);
}

void view_cash_write_put_cents(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, cents);
}

void view_cash_write_put_signed(rows *builder, int64_t cents) {
    if (cents >= 0) rows_literal(builder, "+");
    rows_cents(builder, VIEW_CASH_WRITE_KEY_MONEY, cents);
}

static int32_t view_cash_write_clamped_day(int32_t day) {
    if (day < 0) return 0;
    return day > VIEW_CASH_WRITE_NIGHT_MAX ? VIEW_CASH_WRITE_NIGHT_MAX : day;
}

void view_cash_write_put_date(rows *builder, int32_t night) {
    char shown[DAY_TEXT_BYTES + 1];
    size_t length = eutime_day_to_text(view_cash_write_clamped_day(night), shown, sizeof shown);
    rows_text(builder, VIEW_CASH_WRITE_KEY_DAY, (core_str_t){shown, length});
}

void view_cash_write_put_weekday(rows *builder, int32_t night) {
    int32_t index = ((night % WEEK_DAYS) + WEEK_DAYS) % WEEK_DAYS;
    rows_literal(builder, view_cash_write_days[index]);
}

static void view_cash_write_two_digits(char *place, int64_t value) {
    place[0] = (char)('0' + value / 10 % 10);
    place[1] = (char)('0' + value % 10);
}

static int64_t view_cash_write_clamped_utc(int64_t utc) {
    const int64_t last = (int64_t)VIEW_CASH_WRITE_NIGHT_MAX * VIEW_CASH_WRITE_DAY_SECONDS;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

void view_cash_write_put_local_time(rows *builder, int64_t utc) {
    int64_t clamped = view_cash_write_clamped_utc(utc);
    int32_t day = eutime_local_day(clamped, VIEW_CASH_WRITE_UTC_OFFSET_S);
    int64_t second = clamped + eutime_offset_s(clamped, VIEW_CASH_WRITE_UTC_OFFSET_S) -
                     (int64_t)day * VIEW_CASH_WRITE_DAY_SECONDS;
    char shown[CLOCK_BYTES];
    view_cash_write_put_date(builder, day);
    rows_literal(builder, " ");
    view_cash_write_two_digits(shown, second / SECONDS_HOUR);
    shown[2] = ':';
    view_cash_write_two_digits(shown + 3, second % SECONDS_HOUR / SECONDS_MINUTE);
    rows_text(builder, VIEW_CASH_WRITE_KEY_TIME, (core_str_t){shown, sizeof shown});
}

void view_cash_write_put_person(rows *builder, const view_cash_write_subject *subject, uint32_t person) {
    core_str_t name = money_venue_person_name(subject->venue, person);
    if (name.len > 0u) {
        rows_text(builder, VIEW_CASH_WRITE_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    view_cash_write_put_number(builder, person);
}

void view_cash_write_put_verdict(rows *builder, int64_t difference) {
    uint64_t size = view_cash_write_magnitude(difference);
    if (size == 0u) {
        rows_literal(builder, "exact");
    } else if (size <= VIEW_CASH_WRITE_TILL_CHANGE_CENTS) {
        rows_literal(builder, "within 10.00: till change");
    } else if (size <= VIEW_CASH_WRITE_RECHECK_CENTS) {
        rows_literal(builder, "10.00 to 50.00: recheck the payouts and storno receipts");
    } else {
        rows_literal(builder, "over 50.00: a real gap, walk the cash path");
    }
}

void view_cash_write_put_direction(rows *builder, uint8_t direction) {
    rows_literal(builder, direction == LEDGER_SHARED_OUT ? "out" : "in");
}

void view_cash_write_put_reference(rows *builder, const char *label, uint32_t identifier) {
    if (identifier == 0u) return;
    rows_literal(builder, label);
    view_cash_write_put_number(builder, identifier);
}

void view_cash_write_put_other(rows *builder, const char *what, uint8_t reason) {
    rows_literal(builder, "Refused: the ");
    rows_literal(builder, what);
    rows_literal(builder, " is not valid (reason ");
    view_cash_write_put_number(builder, reason);
    rows_literal(builder, "); nothing changed.\n");
}

void view_cash_write_put_texts_full(rows *builder, const char *advice) {
    rows_literal(builder, "Refused: the cash ledger's text space is full; ");
    rows_literal(builder, advice);
    rows_literal(builder, " Nothing changed.\n");
}
