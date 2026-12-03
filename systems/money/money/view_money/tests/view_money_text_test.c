#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_money/tests/view_money_bench.h"

static const char tips_line[] =
    "Tips 0.00 EUR: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.\n";

static bool open_with_mark(void) {
    bool ready = vmb_reset();
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    vmb_taken(vmb_night_end("2026-12-15"));
    return ready;
}

static bool sale_of(int64_t cash, uint32_t receipts, uint32_t refunds) {
    vmb_figures figures = {.bar = cash, .cash = cash, .receipts = receipts, .refunds = refunds};
    return vmb_receipts(vmb_night("2026-12-14"), &figures);
}

static const char *night_text(bool *is_error) {
    money_answered_money answered = vmb_get_night("2026-12-14");
    return vmb_run(&answered, is_error);
}

static void t_refunds_above_sales_give_negative_amounts(ctest_t *test) {
    static char expected[1024];
    bool is_error = true;
    CHECK(test, open_with_mark() && sale_of(-1505, 1, 1));
    CHECK(test, vmb_forecast("2026-12-14", MONEY_FORECAST_HAND, vmb_local("2026-12-10", 9, 5), 10000));
    strcpy(expected, "Night 2026-12-14 (Monday): final.\n"
                     "Events: none in the calendar.\n"
                     "Income -15.05 EUR (gross, VAT included; tips not included): bar -15.05, door 0.00, other 0.00.\n"
                     "Paid -15.05 EUR: cash -15.05, card 0.00, other 0.00; this includes tips 0.00.\n");
    strcat(expected, tips_line);
    strcat(expected, "Receipts 1, refunds 1, voided 0.\n"
                     "Forecast 100.00 EUR, made 2026-12-10 09:05 by hand.\n"
                     "Difference to expected: -115.05 EUR (-115.1%).\n");
    CHECK_EQ_STR(test, night_text(&is_error), expected);
}

static void t_large_amounts_have_no_thousands_separator(ctest_t *test) {
    const vmb_figures big = {.door = 30000000, .card = 30000000, .receipts = 3};
    bool is_error = true;
    CHECK(test, open_with_mark() && vmb_receipts(vmb_night("2026-12-14"), &big));
    CHECK(test, vmb_forecast("2026-12-14", MONEY_FORECAST_IMPORT, vmb_local("2026-12-10", 9, 5), 100000000));
    CHECK(test, strstr(night_text(&is_error), "Income 300000.00 EUR (gross, VAT included; tips not included): bar 0.00, "
                                              "door 300000.00, other 0.00.\n") != NULL);
    CHECK(test, strstr(night_text(&is_error), "Forecast 1000000.00 EUR, made") != NULL);
    CHECK(test, strstr(night_text(&is_error), "Difference to expected: -700000.00 EUR (-70.0%).\n") != NULL);
}

static bool difference_is(ctest_t *test, int64_t cash, const char *difference) {
    bool is_error = true;
    CHECK(test, open_with_mark());
    CHECK(test, cash == 0 || sale_of(cash, 1, 0));
    CHECK(test, vmb_forecast("2026-12-14", MONEY_FORECAST_IMPORT, vmb_local("2026-12-10", 9, 5), 2000));
    return strstr(night_text(&is_error), difference) != NULL;
}

static void t_percent_rounds_half_away_from_zero(ctest_t *test) {
    CHECK(test, difference_is(test, 2001, "Difference to expected: +0.01 EUR (+0.1%).\n"));
    CHECK(test, difference_is(test, 1999, "Difference to expected: -0.01 EUR (-0.1%).\n"));
    CHECK(test, difference_is(test, 2000, "Difference to expected: +0.00 EUR (+0.0%).\n"));
    CHECK(test, difference_is(test, 2003, "Difference to expected: +0.03 EUR (+0.2%).\n"));
    CHECK(test, difference_is(test, 0, "Difference to expected: -20.00 EUR (-100.0%).\n"));
}

static void t_zero_expected_gives_no_percent(ctest_t *test) {
    static const int64_t parts[4] = {0, 0, 0, 0};
    const money_answered_money list = vmb_list("2026-12-14", "2026-12-14", 0);
    bool is_error = true;
    CHECK(test, open_with_mark() && sale_of(4200, 1, 0));
    CHECK(test, vmb_forecast("2026-12-14", MONEY_FORECAST_IMPORT, vmb_local("2026-12-10", 9, 5), 0));
    CHECK(test, vmb_forecast_parts("2026-12-14", FORECAST_PART_LOW | FORECAST_PART_HIGH | FORECAST_PART_BAR |
                                                     FORECAST_PART_DOOR, parts));
    CHECK(test, strstr(night_text(&is_error),
                       "Forecast 0.00 EUR (low 0.00, high 0.00; bar 0.00, door 0.00), made 2026-12-10 09:05 by import.\n"
                       "Difference to expected: +42.00 EUR (n/a); bar +42.00 EUR (n/a); door +0.00 EUR (n/a).\n") != NULL);
    CHECK(test, strstr(vmb_run(&list, &is_error), "| forecast 0.00, diff +42.00 (n/a) |") != NULL);
}

static void t_summer_time_shows_three_hours_ahead_of_utc(ctest_t *test) {
    const money_answered_money answered = vmb_get_night("2026-07-10");
    bool is_error = true;
    CHECK(test, vmb_reset());
    vmb_set_now(vmb_local("2026-07-20", 12, 0));
    vmb_taken(vmb_local("2026-07-11", 4, 10));
    CHECK(test, vmb_forecast("2026-07-10", MONEY_FORECAST_IMPORT, 1783332000, 50000));
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error),
                 "Night 2026-07-10 (Friday): not final, receipts taken in up to 2026-07-11 04:10; the night ended "
                 "2026-07-11 12:00.\n"
                 "Events: none in the calendar.\n"
                 "No income recorded.\n"
                 "Forecast 500.00 EUR, made 2026-07-06 13:00 by import.\n"
                 "Difference to expected so far: -500.00 EUR (-100.0%).\n");
}

CTEST_SUITE("view_money_text",
            {"refunds_above_sales_give_negative_amounts", t_refunds_above_sales_give_negative_amounts},
            {"large_amounts_have_no_thousands_separator", t_large_amounts_have_no_thousands_separator},
            {"percent_rounds_half_away_from_zero", t_percent_rounds_half_away_from_zero},
            {"zero_expected_gives_no_percent", t_zero_expected_gives_no_percent},
            {"summer_time_shows_three_hours_ahead_of_utc", t_summer_time_shows_three_hours_ahead_of_utc})
