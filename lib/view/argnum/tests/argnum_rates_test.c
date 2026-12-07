#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argnum/tests/kit.h"

enum { RATE_MAX = 2500, QUARTERS_LOW = 4, QUARTERS_HIGH = 32, SPELLING_BYTES = 48 };

static const char rate_text[] = "figures.rate_b: give a percent from 0.00 to 25.00 with two decimals.";
static const char daily_text[] = "daily_hours: give hours from 1 to 8 in quarter hours.";

static const args_field rate_field = {.name = "rate_b", .wrong = rate_text, .low = 0, .high = RATE_MAX};
static const args_field daily_field = {.name = "daily_hours", .wrong = daily_text, .low = QUARTERS_LOW,
                                       .high = QUARTERS_HIGH};

static void t_vat_rate_reads_two_decimal_strings_up_to_the_range(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"rate_b\":\"20.00\"}", ARGS_GIVEN, "", 2000},   {"{\"rate_b\":\"5.00\"}", ARGS_GIVEN, "", 500},
        {"{\"rate_b\":\"05.00\"}", ARGS_GIVEN, "", 500},    {"{\"rate_b\":\"25.00\"}", ARGS_GIVEN, "", 2500},
        {"{\"rate_b\":\"0.00\"}", ARGS_GIVEN, "", 0},       {"{\"rate_b\":\"00.00\"}", ARGS_GIVEN, "", 0},
        {"{\"rate_b\":\"9.50\"}", ARGS_GIVEN, "", 950},     {"{}", ARGS_ABSENT, "", 0},
        {"{\"rate_b\":\"30.00\"}", ARGS_FAILED, rate_text, 0}, {"{\"rate_b\":\"25.01\"}", ARGS_FAILED, rate_text, 0},
        {"{\"rate_b\":\"5.0\"}", ARGS_FAILED, rate_text, 0},   {"{\"rate_b\":\"5\"}", ARGS_FAILED, rate_text, 0},
        {"{\"rate_b\":\"5.000\"}", ARGS_FAILED, rate_text, 0}, {"{\"rate_b\":\"100.0\"}", ARGS_FAILED, rate_text, 0},
        {"{\"rate_b\":\"-1.00\"}", ARGS_FAILED, rate_text, 0}, {"{\"rate_b\":\" 5.00\"}", ARGS_FAILED, rate_text, 0},
        {"{\"rate_b\":\"5,00\"}", ARGS_FAILED, rate_text, 0},  {"{\"rate_b\":5.00}", ARGS_FAILED, rate_text, 0},
        {"{\"rate_b\":null}", ARGS_FAILED, rate_text, 0},      {"{\"rate_b\":\".500\"}", ARGS_FAILED, rate_text, 0},
        {"{\"rate_b\":\"5..0\"}", ARGS_FAILED, rate_text, 0},  {"{\"rate_b\":\"123.45\"}", ARGS_FAILED, rate_text, 0},
        {"{\"rate_b\":\"\"}", ARGS_FAILED, rate_text, 0},      {"{\"rate_b\":\"+5.00\"}", ARGS_FAILED, rate_text, 0},
    };
    static const kit_small_table table = {argnum_vat_rate, &rate_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_small_rows(&table), "");
}

static size_t rate_spelled_wrongly(bool two_units, int64_t hundredths) {
    char spelling[SPELLING_BYTES];
    kit_row row = {spelling, ARGS_GIVEN, "", hundredths};
    kit_small_table table = {argnum_vat_rate, &rate_field, &row, 1};
    if (two_units) snprintf(spelling, sizeof spelling, "{\"rate_b\":\"%02d.%02d\"}", (int)(hundredths / 100), (int)(hundredths % 100));
    if (!two_units) snprintf(spelling, sizeof spelling, "{\"rate_b\":\"%d.%02d\"}", (int)(hundredths / 100), (int)(hundredths % 100));
    return kit_small_rows(&table)[0] != '\0';
}

static void t_vat_rate_reads_every_rate_in_both_spellings(ctest_t *test) {
    size_t wrong = 0;
    for (int64_t hundredths = 0; hundredths <= RATE_MAX; hundredths++) {
        wrong += rate_spelled_wrongly(true, hundredths);
        if (hundredths < 1000) wrong += rate_spelled_wrongly(false, hundredths);
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_daily_hours_reads_quarter_hours_from_one_to_eight(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"daily_hours\":1}", ARGS_GIVEN, "", 4},       {"{\"daily_hours\":1.25}", ARGS_GIVEN, "", 5},
        {"{\"daily_hours\":4}", ARGS_GIVEN, "", 16},      {"{\"daily_hours\":7.75}", ARGS_GIVEN, "", 31},
        {"{\"daily_hours\":8}", ARGS_GIVEN, "", 32},      {"{\"daily_hours\":8.00}", ARGS_GIVEN, "", 32},
        {"{\"daily_hours\":1.5}", ARGS_GIVEN, "", 6},     {"{\"daily_hours\":2.50}", ARGS_GIVEN, "", 10},
        {"{\"daily_hours\":4.1}", ARGS_FAILED, daily_text, 0},   {"{\"daily_hours\":8.25}", ARGS_FAILED, daily_text, 0},
        {"{\"daily_hours\":0.75}", ARGS_FAILED, daily_text, 0},  {"{\"daily_hours\":\"4\"}", ARGS_FAILED, daily_text, 0},
        {"{\"daily_hours\":0}", ARGS_FAILED, daily_text, 0},     {"{\"daily_hours\":10}", ARGS_FAILED, daily_text, 0},
        {"{\"daily_hours\":1.125}", ARGS_FAILED, daily_text, 0}, {"{\"daily_hours\":1.2}", ARGS_FAILED, daily_text, 0},
        {"{\"daily_hours\":-1}", ARGS_FAILED, daily_text, 0},    {"{\"daily_hours\":1e0}", ARGS_FAILED, daily_text, 0},
        {"{\"daily_hours\":4.0e0}", ARGS_FAILED, daily_text, 0}, {"{\"daily_hours\":null}", ARGS_FAILED, daily_text, 0},
        {"{\"daily_hours\":-0}", ARGS_FAILED, daily_text, 0},    {"{\"daily_hours\":4.00}", ARGS_GIVEN, "", 16},
    };
    static const kit_small_table table = {argnum_daily_hours, &daily_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_small_rows(&table), "");
}

static void t_daily_hours_reads_every_quarter_in_every_spelling(ctest_t *test) {
    char spelling[SPELLING_BYTES];
    size_t wrong = 0;
    for (int64_t quarters = QUARTERS_LOW; quarters <= QUARTERS_HIGH; quarters++) {
        int64_t hundredths = quarters * ARGNUM_QUARTER_HUNDREDTHS;
        kit_row row = {spelling, ARGS_GIVEN, "", quarters};
        kit_small_table table = {argnum_daily_hours, &daily_field, &row, 1};
        snprintf(spelling, sizeof spelling, "{\"daily_hours\":%d.%02d}", (int)(hundredths / 100), (int)(hundredths % 100));
        wrong += kit_small_rows(&table)[0] != '\0';
        if (hundredths % 10 == 0) {
            snprintf(spelling, sizeof spelling, "{\"daily_hours\":%d.%d}", (int)(hundredths / 100), (int)(hundredths % 100 / 10));
            wrong += kit_small_rows(&table)[0] != '\0';
        }
        if (hundredths % 100 == 0) {
            snprintf(spelling, sizeof spelling, "{\"daily_hours\":%d}", (int)(hundredths / 100));
            wrong += kit_small_rows(&table)[0] != '\0';
        }
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_a_nested_member_is_read_through_a_reader_on_its_object(ctest_t *test) {
    static const args_field cash_field = {.name = "cash", .wrong = "figures.cash: bad", .low = -10000000000,
                                          .high = 10000000000};
    args_reader *outer = argnum_kit_open("{\"figures\":{\"rate_b\":\"20.00\",\"cash\":-12.5,\"card\":1}}");
    args_reader inner = {.root = args_value(outer, "figures"), .arena = outer->arena, .text = outer->text};
    uint16_t rate = 0;
    int64_t cash = 0;
    CHECK_EQ_U64(test, argnum_vat_rate(&inner, &rate_field, &rate), ARGS_GIVEN);
    CHECK_EQ_U64(test, rate, 2000);
    CHECK_EQ_U64(test, argnum_cents_9(&inner, &cash_field, &cash), ARGS_GIVEN);
    CHECK_EQ_I64(test, cash, -1250);
    CHECK_EQ_U64(test, argnum_vat_rate(&inner, &(args_field){.name = "card", .wrong = rate_text}, &rate), ARGS_FAILED);
    CHECK(test, args_failing(&inner) && !args_failing(outer));
    CHECK_EQ_STR(test, argnum_kit_text(), rate_text);
    CHECK_EQ_U64(test, rate, 2000);
}

CTEST_SUITE("argnum_rates",
            {"vat_rate_reads_two_decimal_strings_up_to_the_range", t_vat_rate_reads_two_decimal_strings_up_to_the_range},
            {"vat_rate_reads_every_rate_in_both_spellings", t_vat_rate_reads_every_rate_in_both_spellings},
            {"daily_hours_reads_quarter_hours_from_one_to_eight", t_daily_hours_reads_quarter_hours_from_one_to_eight},
            {"daily_hours_reads_every_quarter_in_every_spelling", t_daily_hours_reads_every_quarter_in_every_spelling},
            {"a_nested_member_is_read_through_a_reader_on_its_object",
             t_a_nested_member_is_read_through_a_reader_on_its_object})
