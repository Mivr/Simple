#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

enum { MONTH_TEXT_BYTES = 7, YEAR_DIGITS = 4, MONTH_AT = 5, MONTH_DIGITS = 2, DECIMAL = 10, BYTE_BITS = 8 };

int64_t monthcheck_sum(int64_t left, int64_t right) {
    if (right > 0 && left > INT64_MAX - right) return INT64_MAX;
    if (right < 0 && left < INT64_MIN - right) return INT64_MIN;
    return left + right;
}

bool monthcheck_add(int64_t left, int64_t right, int64_t *sum) {
    *sum = monthcheck_sum(left, right);
    return (right <= 0 || left <= INT64_MAX - right) && (right >= 0 || left >= INT64_MIN - right);
}

bool monthcheck_subtract(int64_t left, int64_t right, int64_t *difference) {
    *difference = 0;
    if (right < 0 && left > INT64_MAX + right) return false;
    if (right > 0 && left < INT64_MIN + right) return false;
    *difference = left - right;
    return true;
}

uint64_t monthcheck_magnitude(int64_t value) {
    if (value >= 0) return (uint64_t)value;
    return (uint64_t)(-(value + 1)) + 1u;
}

bool monthcheck_month_first(int32_t month_day) {
    if (month_day < BOOKS_DAY_MIN || month_day > BOOKS_DAY_MAX) return false;
    return eutime_month_first(month_day) == month_day;
}

bool monthcheck_now_s(const ev_head *head, int64_t *now_s) {
    *now_s = 0;
    if (!ev_time_known(head) || head->time_us < MONTHCHECK_MICROSECONDS) return false;
    *now_s = head->time_us / MONTHCHECK_MICROSECONDS;
    return true;
}

int64_t monthcheck_seconds(const ev_head *head) {
    int64_t now_s = 0;
    return monthcheck_now_s(head, &now_s) ? now_s : 0;
}

static int32_t digits_of(const char *text, uint32_t count) {
    int32_t value = 0;
    for (uint32_t position = 0; position < count; position++) value = value * DECIMAL + (text[position] - '0');
    return value;
}

int32_t monthcheck_month_index(int32_t month_day) {
    char text[MONTH_TEXT_BYTES];
    int32_t index;
    if (!monthcheck_month_first(month_day)) return -1;
    if (eutime_month_to_text(month_day, text, sizeof text) != MONTH_TEXT_BYTES) return -1;
    index = (digits_of(text, YEAR_DIGITS) - MONTHCHECK_FIRST_YEAR) * MONTHCHECK_MONTHS_A_YEAR +
            digits_of(text + MONTH_AT, MONTH_DIGITS) - 1;
    return index >= 0 && index < MONTHCHECK_MONTHS ? index : -1;
}

void monthcheck_subject_month(uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t offset, int32_t month_day) {
    uint32_t bits = (uint32_t)month_day;
    for (uint32_t index = 0; index < sizeof bits && offset + index < BOOKS_SUBJECT_BYTES; index++) {
        subject[offset + index] = (uint8_t)(bits >> (BYTE_BITS * index));
    }
}
