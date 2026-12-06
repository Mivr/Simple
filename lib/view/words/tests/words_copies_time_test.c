#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/tests/kit.h"

enum { OLD_DAY_S = 86400, OLD_HOUR_S = 3600, OLD_MINUTE_S = 60, OLD_LAST_DAY = 84005, OLD_TIME_BYTES = 16, OLD_CLOCK_BYTES = 5 };

static int64_t old_held(int64_t utc, int64_t last) {
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

static void old_two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / 10 % 10);
    out[1] = (char)('0' + value % 10);
}

static void old_view_card_put_time(rows *builder, const kit_input *input) {
    char shown[OLD_TIME_BYTES];
    int64_t moment = old_held(input->number, kit_last_day_utc);
    int32_t day = eutime_local_day(moment, KIT_BASE_OFFSET_S);
    int64_t second = moment + eutime_offset_s(moment, KIT_BASE_OFFSET_S) - (int64_t)day * OLD_DAY_S;
    size_t length = eutime_day_to_text(day < 0 ? 0 : (day > OLD_LAST_DAY ? OLD_LAST_DAY : day), shown, EUTIME_DAY_TEXT_BYTES);
    shown[length] = ' ';
    old_two_digits(shown + length + 1, second / OLD_HOUR_S);
    shown[length + 3] = ':';
    old_two_digits(shown + length + 4, second % OLD_HOUR_S / OLD_MINUTE_S);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length + 6});
}

static void old_view_cash_write_put_local_time(rows *builder, const kit_input *input) {
    int64_t clamped = old_held(input->number, kit_last_day_utc);
    int32_t day = eutime_local_day(clamped, KIT_BASE_OFFSET_S);
    int64_t second = clamped + eutime_offset_s(clamped, KIT_BASE_OFFSET_S) - (int64_t)day * OLD_DAY_S;
    char shown[EUTIME_DAY_TEXT_BYTES + 1];
    size_t length = eutime_day_to_text(day < 0 ? 0 : (day > OLD_LAST_DAY ? OLD_LAST_DAY : day), shown, sizeof shown);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length});
    rows_literal(builder, " ");
    old_two_digits(shown, second / OLD_HOUR_S);
    shown[2] = ':';
    old_two_digits(shown + 3, second % OLD_HOUR_S / OLD_MINUTE_S);
    rows_text(builder, KIT_KEY, (core_str_t){shown, OLD_CLOCK_BYTES});
}

static void old_feedback_view_put_time(rows *builder, const kit_input *input) {
    char shown[OLD_TIME_BYTES];
    int64_t moment = old_held(input->number, kit_last_noon_utc);
    int64_t local = moment + eutime_offset_s(moment, KIT_BASE_OFFSET_S);
    int64_t second_of_day = local % OLD_DAY_S;
    size_t length = eutime_day_to_text(eutime_local_day(moment, KIT_BASE_OFFSET_S), shown, sizeof shown);
    shown[length++] = ' ';
    old_two_digits(shown + length, second_of_day / OLD_HOUR_S);
    shown[length + 2] = ':';
    old_two_digits(shown + length + 3, second_of_day % OLD_HOUR_S / OLD_MINUTE_S);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length + 5});
}

static void old_sync_view_put_time(rows *builder, const kit_input *input) {
    char shown[OLD_TIME_BYTES];
    int64_t seconds = old_held(input->number, kit_last_local_utc);
    int32_t day = eutime_local_day(seconds, KIT_BASE_OFFSET_S);
    int64_t second = seconds + eutime_offset_s(seconds, KIT_BASE_OFFSET_S) - (int64_t)day * OLD_DAY_S;
    size_t length = eutime_day_to_text(day, shown, EUTIME_DAY_TEXT_BYTES);
    shown[length] = ' ';
    shown[length + 1] = (char)('0' + second / OLD_HOUR_S / 10);
    shown[length + 2] = (char)('0' + second / OLD_HOUR_S % 10);
    shown[length + 3] = ':';
    old_two_digits(shown + length + 4, second / OLD_MINUTE_S % OLD_MINUTE_S);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length + 6});
}

static void new_time_held_at_last_day(rows *builder, const kit_input *input) {
    words_put_time(builder, KIT_KEY, input->number > kit_last_day_utc ? kit_last_day_utc : input->number, KIT_BASE_OFFSET_S);
}

static void new_time_held_at_last_noon(rows *builder, const kit_input *input) {
    words_put_time(builder, KIT_KEY, input->number > kit_last_noon_utc ? kit_last_noon_utc : input->number, KIT_BASE_OFFSET_S);
}

static void new_time(rows *builder, const kit_input *input) {
    words_put_time(builder, KIT_KEY, input->number, KIT_BASE_OFFSET_S);
}

static void new_time_text(rows *builder, const kit_input *input) {
    char shown[WORDS_TIME_BYTES];
    int64_t utc = input->number > kit_last_day_utc ? kit_last_day_utc : input->number;
    rows_text(builder, KIT_KEY, (core_str_t){shown, words_time_text(utc, KIT_BASE_OFFSET_S, shown, sizeof shown)});
}

static void t_the_time_copies_print_as_words_put_time(ctest_t *test) {
    size_t count = 0;
    const int64_t *instants = kit_instants(&count);
    CHECK(test, count > 200000u);
    CHECK_EQ_U64(test, kit_differ(old_view_card_put_time, new_time_held_at_last_day, instants, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_view_card_put_time, new_time_text, instants, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_view_cash_write_put_local_time, new_time_held_at_last_day, instants, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_feedback_view_put_time, new_time_held_at_last_noon, instants, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_sync_view_put_time, new_time, instants, count), 0);
}

static void old_view_status_put_clock(rows *builder, const kit_input *input) {
    int64_t held = old_held(input->number, kit_last_utc);
    int64_t second = (held + eutime_offset_s(held, KIT_BASE_OFFSET_S)) % OLD_DAY_S;
    char shown[OLD_CLOCK_BYTES];
    old_two_digits(shown, second / OLD_HOUR_S);
    shown[2] = ':';
    old_two_digits(shown + 3, second % OLD_HOUR_S / OLD_MINUTE_S);
    rows_text(builder, KIT_KEY, (core_str_t){shown, sizeof shown});
}

static void old_view_report_put_clock(rows *builder, const kit_input *input) {
    int64_t seconds = old_held(input->number, kit_last_utc);
    int64_t local = seconds + eutime_offset_s(seconds, KIT_BASE_OFFSET_S);
    int64_t second = (local % OLD_DAY_S + OLD_DAY_S) % OLD_DAY_S;
    char shown[OLD_CLOCK_BYTES];
    shown[0] = (char)('0' + second / OLD_HOUR_S / 10 % 10);
    shown[1] = (char)('0' + second / OLD_HOUR_S % 10);
    shown[2] = ':';
    shown[3] = (char)('0' + second % OLD_HOUR_S / OLD_MINUTE_S / 10 % 10);
    shown[4] = (char)('0' + second % OLD_HOUR_S / OLD_MINUTE_S % 10);
    rows_text(builder, KIT_KEY, (core_str_t){shown, sizeof shown});
}

static void new_clock(rows *builder, const kit_input *input) {
    words_put_clock(builder, KIT_KEY, input->number, KIT_BASE_OFFSET_S);
}

static void t_the_clock_copies_print_as_words_put_clock(ctest_t *test) {
    size_t count = 0;
    const int64_t *instants = kit_instants(&count);
    CHECK_EQ_U64(test, kit_differ(old_view_status_put_clock, new_clock, instants, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_view_report_put_clock, new_clock, instants, count), 0);
}

static void old_view_records_put_hm(rows *builder, const kit_input *input) {
    int64_t minutes = input->number;
    uint64_t size = minutes < 0 ? (uint64_t)0 - (uint64_t)minutes : (uint64_t)minutes;
    char digits[2];
    digits[0] = (char)('0' + (size % 60u) / 10u % 10u);
    digits[1] = (char)('0' + size % 60u % 10u);
    if (minutes < 0) rows_literal(builder, "-");
    rows_unsigned(builder, KIT_KEY, size / 60u);
    rows_literal(builder, ":");
    rows_text(builder, KIT_KEY, (core_str_t){digits, sizeof digits});
}

static void new_hours_minutes(rows *builder, const kit_input *input) {
    words_put_hours_minutes(builder, KIT_KEY, input->number);
}

static void t_the_hours_and_minutes_copies_print_as_words_put_hours_minutes(ctest_t *test) {
    size_t count = 0;
    const int64_t *amounts = kit_amounts(&count);
    CHECK(test, count > 100000u);
    CHECK_EQ_U64(test, kit_differ(old_view_records_put_hm, new_hours_minutes, amounts, count), 0);
}

CTEST_SUITE("words_copies_time",
    {"the_time_copies_print_as_words_put_time", t_the_time_copies_print_as_words_put_time},
    {"the_clock_copies_print_as_words_put_clock", t_the_clock_copies_print_as_words_put_clock},
    {"the_hours_and_minutes_copies_print_as_words_put_hours_minutes", t_the_hours_and_minutes_copies_print_as_words_put_hours_minutes})
