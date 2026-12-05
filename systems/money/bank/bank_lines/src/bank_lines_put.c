#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/bank_lines/bank_lines.h"

enum { SECONDS_DAY = 86400, SECONDS_HOUR = 3600, SECONDS_MINUTE = 60, CLOCK_BYTES = 6 };

int32_t bank_lines_clamped_day(int64_t day) {
    if (day < 0) return 0;
    return day > BANK_LINES_LAST_DAY ? BANK_LINES_LAST_DAY : (int32_t)day;
}

int64_t bank_lines_clamped_moment(int64_t utc) {
    int64_t last = (int64_t)BANK_LINES_LAST_DAY * SECONDS_DAY;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

int64_t bank_lines_sum(int64_t first, int64_t second) {
    if (second > 0 && first > INT64_MAX - second) return INT64_MAX;
    if (second < 0 && first < INT64_MIN - second) return INT64_MIN;
    return first + second;
}

uint32_t bank_lines_limit(uint32_t start) {
    return start + BANK_LINES_TEXT_BUDGET - BANK_LINES_NOT_SHOWN_RESERVE;
}

static void bank_lines_two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / 10 % 10);
    out[1] = (char)('0' + value % 10);
}

void bank_lines_put_date(rows *builder, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(bank_lines_clamped_day(day), shown, sizeof shown);
    rows_text(builder, BANK_LINES_KEY_DATE, (core_str_t){shown, length});
}

void bank_lines_put_time(rows *builder, int64_t utc) {
    char shown[EUTIME_DAY_TEXT_BYTES + CLOCK_BYTES];
    int64_t moment = bank_lines_clamped_moment(utc);
    int32_t day = eutime_local_day(moment, BANK_LINES_UTC_OFFSET_S);
    int64_t second = moment + eutime_offset_s(moment, BANK_LINES_UTC_OFFSET_S) - (int64_t)day * SECONDS_DAY;
    size_t length = eutime_day_to_text(bank_lines_clamped_day(day), shown, EUTIME_DAY_TEXT_BYTES);
    shown[length] = ' ';
    bank_lines_two_digits(shown + length + 1, second / SECONDS_HOUR);
    shown[length + 3] = ':';
    bank_lines_two_digits(shown + length + 4, second % SECONDS_HOUR / SECONDS_MINUTE);
    rows_text(builder, BANK_LINES_KEY_TIME, (core_str_t){shown, length + CLOCK_BYTES});
}

void bank_lines_put_money(rows *builder, int64_t cents, uint16_t currency) {
    rows_cents(builder, BANK_LINES_KEY_AMOUNT, cents);
    if (currency == BANK_LINES_CURRENCY_EUR) rows_literal(builder, " EUR");
}

void bank_lines_put_eur(rows *builder, int64_t cents) {
    bank_lines_put_money(builder, cents, BANK_LINES_CURRENCY_EUR);
}

void bank_lines_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset) {
    rows_unsigned(builder, BANK_LINES_KEY_NUMBER, not_shown);
    rows_literal(builder, " more not shown; call again with offset ");
    rows_unsigned(builder, BANK_LINES_KEY_OFFSET, next_offset);
    rows_literal(builder, ".\n");
}
