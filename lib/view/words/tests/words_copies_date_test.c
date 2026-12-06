#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/tests/kit.h"

enum { OLD_LAST_DAY = 84005, OLD_MONTH_BYTES = 8 };

static const int64_t old_last_noon_utc = 7258107599;

static int32_t old_clamped_day(int64_t day) {
    if (day < 0) return 0;
    return day > OLD_LAST_DAY ? OLD_LAST_DAY : (int32_t)day;
}

static int32_t old_clamped_night(int32_t night) {
    if (night < 0) return 0;
    return night > OLD_LAST_DAY ? OLD_LAST_DAY : night;
}

static void old_view_lines_put_date(rows *builder, const kit_input *input) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(old_clamped_day(input->number), shown, sizeof shown);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length});
}

static void old_view_shifts_put_day(rows *builder, const kit_input *input) {
    char shown[EUTIME_DAY_TEXT_BYTES + 1];
    size_t length = eutime_day_to_text(old_clamped_night((int32_t)input->number), shown, sizeof shown);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length});
}

static void old_calendar_view_put_day(rows *builder, const kit_input *input) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    int32_t day = (int32_t)input->number;
    int32_t clamped = day < 0 ? 0 : (day > OLD_LAST_DAY ? OLD_LAST_DAY : day);
    size_t length = eutime_day_to_text(clamped, shown, sizeof shown);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length});
}

static void old_bank_ask_put_day(rows *builder, const kit_input *input) {
    char shown[EUTIME_DAY_TEXT_BYTES + 6];
    int64_t kept = input->number < 0 ? 0 : input->number;
    if (kept > OLD_LAST_DAY) kept = OLD_LAST_DAY;
    rows_text(builder, KIT_KEY, (core_str_t){shown, eutime_day_to_text((int32_t)kept, shown, sizeof shown)});
}

static void new_date(rows *builder, const kit_input *input) {
    words_put_date(builder, KIT_KEY, input->number);
}

static void new_date_of_night(rows *builder, const kit_input *input) {
    words_put_date(builder, KIT_KEY, (int32_t)input->number);
}

static void new_date_text(rows *builder, const kit_input *input) {
    char shown[WORDS_DATE_BYTES];
    rows_text(builder, KIT_KEY, (core_str_t){shown, words_date_text(input->number, shown, sizeof shown)});
}

static void old_feedback_view_put_date(rows *builder, const kit_input *input) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    int64_t moment = input->number < 0 ? 0 : (input->number > old_last_noon_utc ? old_last_noon_utc : input->number);
    int32_t day = eutime_local_day(moment, KIT_BASE_OFFSET_S);
    rows_text(builder, KIT_KEY, (core_str_t){shown, eutime_day_to_text(day, shown, sizeof shown)});
}

static void new_feedback_view_put_date(rows *builder, const kit_input *input) {
    int64_t moment = input->number > old_last_noon_utc ? old_last_noon_utc : input->number;
    words_put_date(builder, KIT_KEY, eutime_local_day(moment, KIT_BASE_OFFSET_S));
}

static void t_the_day_clamped_copies_print_as_words_put_date(ctest_t *test) {
    size_t count = 0;
    const int64_t *days = kit_days(&count);
    CHECK(test, count > 90000u);
    CHECK_EQ_U64(test, kit_differ(old_view_lines_put_date, new_date, days, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_view_shifts_put_day, new_date_of_night, days, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_calendar_view_put_day, new_date_of_night, days, count), 0);
}

static void t_the_buffer_copies_print_as_words_date_text(ctest_t *test) {
    size_t count = 0;
    const int64_t *days = kit_days(&count);
    CHECK_EQ_U64(test, kit_differ(old_bank_ask_put_day, new_date_text, days, count), 0);
}

static void t_the_feedback_date_of_an_instant_prints_as_words_put_date(ctest_t *test) {
    size_t count = 0;
    const int64_t *instants = kit_instants(&count);
    CHECK(test, count > 100000u);
    CHECK_EQ_U64(test, kit_differ(old_feedback_view_put_date, new_feedback_view_put_date, instants, count), 0);
}

static void old_view_report_put_month(rows *builder, const kit_input *input) {
    char shown[OLD_MONTH_BYTES];
    size_t length = eutime_month_to_text(eutime_month_first(old_clamped_night((int32_t)input->number)), shown, sizeof shown);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length});
}

static void old_view_match_put_month(rows *builder, const kit_input *input) {
    char shown[OLD_MONTH_BYTES];
    size_t length = eutime_month_to_text(eutime_month_first(old_clamped_day(input->number)), shown, sizeof shown);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length});
}

static void old_notify_view_put_month_text(rows *builder, const kit_input *input) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_month_to_text((int32_t)input->number, shown, sizeof shown);
    rows_text(builder, KIT_KEY, (core_str_t){shown, written});
}

static void new_month(rows *builder, const kit_input *input) {
    words_put_month(builder, KIT_KEY, input->number);
}

static void new_month_of_night(rows *builder, const kit_input *input) {
    words_put_month(builder, KIT_KEY, (int32_t)input->number);
}

static void new_month_text(rows *builder, const kit_input *input) {
    char shown[WORDS_MONTH_BYTES];
    rows_text(builder, KIT_KEY, (core_str_t){shown, words_month_text((int32_t)input->number, shown, sizeof shown)});
}

static void t_the_month_copies_print_as_words_put_month(ctest_t *test) {
    size_t count = 0;
    const int64_t *days = kit_days(&count);
    CHECK_EQ_U64(test, kit_differ(old_view_match_put_month, new_month, days, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_view_report_put_month, new_month_of_night, days, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_notify_view_put_month_text, new_month_of_night, days, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_view_report_put_month, new_month_text, days, count), 0);
}

CTEST_SUITE("words_copies_date",
    {"the_day_clamped_copies_print_as_words_put_date", t_the_day_clamped_copies_print_as_words_put_date},
    {"the_buffer_copies_print_as_words_date_text", t_the_buffer_copies_print_as_words_date_text},
    {"the_feedback_date_of_an_instant_prints_as_words_put_date", t_the_feedback_date_of_an_instant_prints_as_words_put_date},
    {"the_month_copies_print_as_words_put_month", t_the_month_copies_print_as_words_put_month})
