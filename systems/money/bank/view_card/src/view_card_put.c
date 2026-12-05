#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/view_card/src/view_card_glue.h"

enum { SECONDS_DAY = 86400, SECONDS_HOUR = 3600, SECONDS_MINUTE = 60, DAYS_WEEK = 7, CLOCK_BYTES = 6, WEEKDAY_SHORT = 3 };

static const char *const view_card_weekdays[DAYS_WEEK] = {"Thursday", "Friday",  "Saturday", "Sunday",
                                                          "Monday",   "Tuesday", "Wednesday"};

int32_t view_card_clamped_day(int64_t day) {
    if (day < 0) return 0;
    return day > VIEW_CARD_LAST_DAY ? VIEW_CARD_LAST_DAY : (int32_t)day;
}

int64_t view_card_clamped_moment(int64_t utc) {
    int64_t last = (int64_t)VIEW_CARD_LAST_DAY * SECONDS_DAY;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

static void view_card_two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / 10 % 10);
    out[1] = (char)('0' + value % 10);
}

void view_card_put_date(rows *builder, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(view_card_clamped_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_CARD_KEY_DATE, (core_str_t){shown, length});
}

void view_card_put_weekday(rows *builder, int32_t night, bool full_name) {
    const char *name = view_card_weekdays[((night % DAYS_WEEK) + DAYS_WEEK) % DAYS_WEEK];
    rows_text(builder, VIEW_CARD_KEY_WEEKDAY, (core_str_t){name, full_name ? strlen(name) : WEEKDAY_SHORT});
}

void view_card_put_night(rows *builder, int32_t night) {
    view_card_put_date(builder, night);
    rows_literal(builder, " (");
    view_card_put_weekday(builder, night, true);
    rows_literal(builder, ")");
}

void view_card_put_time(rows *builder, int64_t utc) {
    char shown[EUTIME_DAY_TEXT_BYTES + CLOCK_BYTES];
    int64_t moment = view_card_clamped_moment(utc);
    int32_t day = eutime_local_day(moment, VIEW_CARD_UTC_OFFSET_S);
    int64_t second = moment + eutime_offset_s(moment, VIEW_CARD_UTC_OFFSET_S) - (int64_t)day * SECONDS_DAY;
    size_t length = eutime_day_to_text(view_card_clamped_day(day), shown, EUTIME_DAY_TEXT_BYTES);
    shown[length] = ' ';
    view_card_two_digits(shown + length + 1, second / SECONDS_HOUR);
    shown[length + 3] = ':';
    view_card_two_digits(shown + length + 4, second % SECONDS_HOUR / SECONDS_MINUTE);
    rows_text(builder, VIEW_CARD_KEY_TIME, (core_str_t){shown, length + CLOCK_BYTES});
}

void view_card_put_money(rows *builder, int64_t cents, uint16_t currency) {
    rows_cents(builder, VIEW_CARD_KEY_AMOUNT, cents);
    if (currency == VIEW_CARD_CURRENCY_EUR) rows_literal(builder, " EUR");
}

void view_card_put_signed_money(rows *builder, int64_t cents, uint16_t currency) {
    if (cents >= 0) rows_literal(builder, "+");
    view_card_put_money(builder, cents, currency);
}

void view_card_put_eur(rows *builder, int64_t cents) {
    view_card_put_money(builder, cents, VIEW_CARD_CURRENCY_EUR);
}

void view_card_put_count(rows *builder, uint64_t count, const view_card_noun *noun) {
    rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? noun->one : noun->many);
}

void view_card_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset) {
    rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, not_shown);
    rows_literal(builder, " more not shown; call again with offset ");
    rows_unsigned(builder, VIEW_CARD_KEY_OFFSET, next_offset);
    rows_literal(builder, ".\n");
}

uint32_t view_card_limit(uint32_t start) {
    return start + VIEW_CARD_TEXT_BUDGET - VIEW_CARD_NOT_SHOWN_RESERVE;
}
