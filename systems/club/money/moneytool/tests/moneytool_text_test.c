#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/moneytool/tests/mtfx.h"

static const char tips_line[] =
    "Tips 0.00 EUR: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.\n";

static bool open_with_mark(void) {
    return mtfx_open(mtfx_local("2026-12-20", 12, 0)) && mtfx_taken(mtfx_night_end("2026-12-15"));
}

static bool sale_of(uint32_t id, int32_t cash, uint8_t kind) {
    mtfx_receipt_t receipt = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 0, 0, 0};
    receipt.cash = cash;
    receipt.kind = kind;
    return mtfx_receipts(id, 1, "2026-12-14", &receipt);
}

static const char *night_text(bool *is_error) {
    return mtfx_call("get_night_income", "{\"date\":\"2026-12-14\"}", is_error);
}

static void t_refunds_above_sales_give_negative_amounts(ctest_t *t) {
    static char expected[1024];
    bool is_error = true;
    CHECK(t, open_with_mark());
    CHECK(t, sale_of(1, 1000, SALES_KIND_SALE));
    CHECK(t, sale_of(2, 2505, SALES_KIND_REFUND));
    CHECK(t, mtfx_forecast("2026-12-14", FORECAST_SOURCE_HAND, mtfx_local("2026-12-10", 9, 5), 10000, 0, NULL));
    strcpy(expected, "Night 2026-12-14 (Monday): final.\n"
                     "Events: none in the calendar.\n"
                     "Income -15.05 EUR (gross, VAT included; tips not included): bar -15.05, door 0.00, other 0.00.\n"
                     "Paid -15.05 EUR: cash -15.05, card 0.00, other 0.00; this includes tips 0.00.\n");
    strcat(expected, tips_line);
    strcat(expected, "Receipts 1, refunds 1, voided 0.\n"
                     "Forecast 100.00 EUR, made 2026-12-10 09:05 by hand.\n"
                     "Difference to expected: -115.05 EUR (-115.1%).\n");
    CHECK_EQ_STR(t, night_text(&is_error), expected);
}

static void t_large_amounts_have_no_thousands_separator(ctest_t *t) {
    static const mtfx_receipt_t big = {SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 10000000, 0, 0};
    bool is_error = true;
    CHECK(t, open_with_mark());
    CHECK(t, mtfx_receipts(1, 3, "2026-12-14", &big));
    CHECK(t, mtfx_forecast("2026-12-14", FORECAST_SOURCE_IMPORT, mtfx_local("2026-12-10", 9, 5), 100000000, 0, NULL));
    CHECK(t, strstr(night_text(&is_error), "Income 300000.00 EUR (gross, VAT included; tips not included): bar 0.00, "
                                           "door 300000.00, other 0.00.\n") != NULL);
    CHECK(t, strstr(night_text(&is_error), "Forecast 1000000.00 EUR, made") != NULL);
    CHECK(t, strstr(night_text(&is_error), "Difference to expected: -700000.00 EUR (-70.0%).\n") != NULL);
}

static void check_difference(ctest_t *t, int32_t cash, const char *difference) {
    bool is_error = true;
    CHECK(t, open_with_mark());
    CHECK(t, cash == 0 || sale_of(1, cash, SALES_KIND_SALE));
    CHECK(t, mtfx_forecast("2026-12-14", FORECAST_SOURCE_IMPORT, mtfx_local("2026-12-10", 9, 5), 2000, 0, NULL));
    CHECK(t, strstr(night_text(&is_error), difference) != NULL);
}

static void t_percent_rounds_half_away_from_zero(ctest_t *t) {
    check_difference(t, 2001, "Difference to expected: +0.01 EUR (+0.1%).\n");
    check_difference(t, 1999, "Difference to expected: -0.01 EUR (-0.1%).\n");
    check_difference(t, 2000, "Difference to expected: +0.00 EUR (+0.0%).\n");
    check_difference(t, 2003, "Difference to expected: +0.03 EUR (+0.2%).\n");
    check_difference(t, 0, "Difference to expected: -20.00 EUR (-100.0%).\n");
}

static void t_zero_expected_gives_no_percent(ctest_t *t) {
    static const int64_t parts[4] = {0, 0, 0, 0};
    bool is_error = true;
    CHECK(t, open_with_mark());
    CHECK(t, sale_of(1, 4200, SALES_KIND_SALE));
    CHECK(t, mtfx_forecast("2026-12-14", FORECAST_SOURCE_IMPORT, mtfx_local("2026-12-10", 9, 5), 0,
                           FORECAST_HAS_LOW | FORECAST_HAS_HIGH | FORECAST_HAS_BAR | FORECAST_HAS_DOOR, parts));
    CHECK(t, strstr(night_text(&is_error),
                    "Forecast 0.00 EUR (low 0.00, high 0.00; bar 0.00, door 0.00), made 2026-12-10 09:05 by import.\n"
                    "Difference to expected: +42.00 EUR (n/a); bar +42.00 EUR (n/a); door +0.00 EUR (n/a).\n") != NULL);
    CHECK(t, strstr(mtfx_call("list_income", "{\"from_date\":\"2026-12-14\",\"to_date\":\"2026-12-14\"}", &is_error),
                    "| forecast 0.00, diff +42.00 (n/a) |") != NULL);
}

static void t_summer_time_shows_three_hours_ahead_of_utc(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-07-20", 12, 0)));
    CHECK(t, mtfx_taken(mtfx_local("2026-07-11", 4, 10)));
    CHECK(t, mtfx_forecast("2026-07-10", FORECAST_SOURCE_IMPORT, 1783332000, 50000, 0, NULL));
    CHECK_EQ_STR(t, mtfx_call("get_night_income", "{\"date\":\"2026-07-10\"}", &is_error),
                 "Night 2026-07-10 (Friday): not final, receipts taken in up to 2026-07-11 04:10; the night ended "
                 "2026-07-11 12:00.\n"
                 "Events: none in the calendar.\n"
                 "No income recorded.\n"
                 "Forecast 500.00 EUR, made 2026-07-06 13:00 by import.\n"
                 "Difference to expected so far: -500.00 EUR (-100.0%).\n");
}

CTEST_SUITE("moneytool_text", {"refunds_above_sales_give_negative_amounts", t_refunds_above_sales_give_negative_amounts},
            {"large_amounts_have_no_thousands_separator", t_large_amounts_have_no_thousands_separator},
            {"percent_rounds_half_away_from_zero", t_percent_rounds_half_away_from_zero},
            {"zero_expected_gives_no_percent", t_zero_expected_gives_no_percent},
            {"summer_time_shows_three_hours_ahead_of_utc", t_summer_time_shows_three_hours_ahead_of_utc})
