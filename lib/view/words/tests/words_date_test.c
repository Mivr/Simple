#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/words/tests/kit.h"

static const char *date_of(int64_t day) {
    words_put_date(kit_begin(), KIT_KEY, day);
    return kit_end();
}

static const char *month_of(int64_t day) {
    words_put_month(kit_begin(), KIT_KEY, day);
    return kit_end();
}

static void t_a_day_is_written_as_year_month_day(ctest_t *test) {
    CHECK_EQ_STR(test, date_of(0), "1970-01-01");
    CHECK_EQ_STR(test, date_of(19723), "2024-01-01");
    CHECK_EQ_STR(test, date_of(19768), "2024-02-15");
    CHECK_EQ_STR(test, date_of(47481), "2099-12-31");
    CHECK_EQ_STR(test, date_of(WORDS_LAST_DAY), "2199-12-31");
}

static void t_a_day_before_1970_is_held_at_its_first_day(ctest_t *test) {
    CHECK_EQ_STR(test, date_of(-1), "1970-01-01");
    CHECK_EQ_STR(test, date_of(INT32_MIN), "1970-01-01");
    CHECK_EQ_STR(test, date_of(INT64_MIN), "1970-01-01");
}

static void t_a_day_after_2199_is_held_at_its_last_day(ctest_t *test) {
    CHECK_EQ_STR(test, date_of(WORDS_LAST_DAY + 1), "2199-12-31");
    CHECK_EQ_STR(test, date_of(INT32_MAX), "2199-12-31");
    CHECK_EQ_STR(test, date_of(INT64_MAX), "2199-12-31");
}

static void t_the_date_is_one_text_cell_under_the_key_given(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 1, 0, ROWS_TAG_TEXT, KIT_KEY, 10, 0,
                                             '2',          '0', '2', '4', '-', '0', '1', '-', '0', '1'};
    CHECK_EQ_STR(test, date_of(19723), "2024-01-01");
    CHECK_EQ_MEM(test, kit_cells(), kit_cells_bytes(), expected, sizeof expected);
}

static void t_the_date_text_needs_ten_bytes(ctest_t *test) {
    char shown[WORDS_DATE_BYTES + 1];
    memset(shown, 'x', sizeof shown);
    CHECK_EQ_U64(test, words_date_text(0, shown, WORDS_DATE_BYTES - 1), 0);
    CHECK_EQ_U64(test, words_date_text(0, NULL, sizeof shown), 0);
    CHECK_EQ_U64(test, (uint64_t)(unsigned char)shown[0], 'x');
    CHECK_EQ_U64(test, words_date_text(0, shown, WORDS_DATE_BYTES), WORDS_DATE_BYTES);
    CHECK_EQ_U64(test, (uint64_t)(unsigned char)shown[WORDS_DATE_BYTES], 'x');
}

static void t_a_month_is_written_as_year_and_month(ctest_t *test) {
    CHECK_EQ_STR(test, month_of(19768), "2024-02");
    CHECK_EQ_STR(test, month_of(10957), "2000-01");
    CHECK_EQ_STR(test, month_of(47481), "2099-12");
}

static void t_a_month_outside_2000_to_2099_is_empty(ctest_t *test) {
    CHECK_EQ_STR(test, month_of(10956), "");
    CHECK_EQ_STR(test, month_of(47482), "");
    CHECK_EQ_STR(test, month_of(-5), "");
    CHECK_EQ_STR(test, month_of(INT64_MAX), "");
    CHECK_EQ_STR(test, month_of(INT64_MIN), "");
}

static void t_the_month_text_needs_seven_bytes(ctest_t *test) {
    char shown[WORDS_MONTH_BYTES];
    CHECK_EQ_U64(test, words_month_text(19768, shown, WORDS_MONTH_BYTES - 1), 0);
    CHECK_EQ_U64(test, words_month_text(19768, NULL, sizeof shown), 0);
    CHECK_EQ_U64(test, words_month_text(19768, shown, sizeof shown), WORDS_MONTH_BYTES);
    CHECK_EQ_MEM(test, shown, sizeof shown, "2024-02", WORDS_MONTH_BYTES);
}

CTEST_SUITE("words_date",
    {"a_day_is_written_as_year_month_day", t_a_day_is_written_as_year_month_day},
    {"a_day_before_1970_is_held_at_its_first_day", t_a_day_before_1970_is_held_at_its_first_day},
    {"a_day_after_2199_is_held_at_its_last_day", t_a_day_after_2199_is_held_at_its_last_day},
    {"the_date_is_one_text_cell_under_the_key_given", t_the_date_is_one_text_cell_under_the_key_given},
    {"the_date_text_needs_ten_bytes", t_the_date_text_needs_ten_bytes},
    {"a_month_is_written_as_year_and_month", t_a_month_is_written_as_year_and_month},
    {"a_month_outside_2000_to_2099_is_empty", t_a_month_outside_2000_to_2099_is_empty},
    {"the_month_text_needs_seven_bytes", t_the_month_text_needs_seven_bytes})
