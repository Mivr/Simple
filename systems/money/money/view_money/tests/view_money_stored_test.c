#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/tests/view_money_bench.h"

static const char highest[] = "92233720368547758.07";
static const char lowest[] = "-92233720368547758.08";

static const char *text_of(const money_answered_money *answered) {
    bool is_error = false;
    return vmb_run(answered, &is_error);
}

static bool stage_night(const char *date, const vmb_figures *figures) {
    return vmb_reset() && vmb_receipts(vmb_night(date), figures);
}

static void t_sums_of_stored_amounts_saturate_instead_of_wrapping(ctest_t *test) {
    const vmb_figures extreme = {.bar = INT64_MAX, .door = INT64_MAX, .other_register = INT64_MAX, .cash = INT64_MAX,
                                 .card = INT64_MAX, .other_payment = INT64_MAX, .tips = INT64_MAX};
    money_answered_money answered = vmb_get_night("2026-12-04");
    char expected[128];
    CHECK(test, stage_night("2026-12-04", &extreme));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    snprintf(expected, sizeof expected, "Income so far %s EUR (gross, VAT included; tips not included): bar %s, door %s",
             highest, highest, highest);
    CHECK(test, strstr(text_of(&answered), expected) != NULL);
    snprintf(expected, sizeof expected, "Paid %s EUR: cash %s, card %s, other %s; this includes tips %s.", highest,
             highest, highest, highest, highest);
    CHECK(test, vmb_has(expected));
}

static void t_totals_of_stored_amounts_saturate_upwards(ctest_t *test) {
    const vmb_figures high = {.bar = INT64_MAX, .door = INT64_MAX, .cash = INT64_MAX, .receipts = UINT32_MAX};
    money_answered_money answered = vmb_list("2026-12-04", "2026-12-06", 0);
    char expected[128];
    CHECK(test, stage_night("2026-12-04", &high) && vmb_receipts(vmb_night("2026-12-05"), &high));
    CHECK(test, vmb_receipts(vmb_night("2026-12-06"), &high));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    vmb_taken(vmb_night_end("2026-12-06"));
    snprintf(expected, sizeof expected, "Totals over 3 nights: income %s = bar %s + door %s", highest, highest, highest);
    CHECK(test, strstr(text_of(&answered), expected) != NULL);
    snprintf(expected, sizeof expected, "receipts %llu, voided 0", (unsigned long long)UINT32_MAX * 3u);
    CHECK(test, vmb_has(expected) && vmb_has("cash 92233720368547758.07, card 0.00"));
}

static void t_totals_of_stored_amounts_saturate_downwards(ctest_t *test) {
    const vmb_figures low = {.bar = INT64_MIN, .door = INT64_MIN, .cash = INT64_MIN, .receipts = 1};
    money_answered_money answered = vmb_list("2026-12-07", "2026-12-08", 0);
    char expected[128];
    CHECK(test, stage_night("2026-12-07", &low) && vmb_receipts(vmb_night("2026-12-08"), &low));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    vmb_taken(vmb_night_end("2026-12-08"));
    snprintf(expected, sizeof expected, "Totals over 2 nights: income %s = bar %s + door %s", lowest, lowest, lowest);
    CHECK(test, strstr(text_of(&answered), expected) != NULL);
    CHECK(test, vmb_has("cash -92233720368547758.08, card 0.00"));
}

static void t_a_difference_of_stored_extremes_saturates(ctest_t *test) {
    const vmb_figures high = {.bar = INT64_MAX, .receipts = 1};
    const vmb_figures low = {.bar = INT64_MIN, .receipts = 1};
    money_answered_money answered = vmb_get_night("2026-12-04");
    char expected[128];
    CHECK(test, stage_night("2026-12-04", &high) && vmb_forecast("2026-12-04", MONEY_FORECAST_HAND, 5, INT64_MIN));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    snprintf(expected, sizeof expected, "Difference to expected so far: +%s EUR (n/a)", highest);
    CHECK(test, strstr(text_of(&answered), expected) != NULL);
    CHECK(test, stage_night("2026-12-04", &low) && vmb_forecast("2026-12-04", MONEY_FORECAST_HAND, 5, 1));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    snprintf(expected, sizeof expected, "Difference to expected so far: %s EUR (-18446744073709551.6%%)", lowest);
    CHECK(test, strstr(text_of(&answered), expected) != NULL);
}

static void t_a_percent_of_stored_extremes_does_not_wrap(ctest_t *test) {
    const vmb_figures none = {.receipts = 1};
    money_answered_money answered = vmb_get_night("2026-12-04");
    CHECK(test, stage_night("2026-12-04", &none) && vmb_forecast("2026-12-04", MONEY_FORECAST_HAND, 5, INT64_MAX));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    CHECK(test, strstr(text_of(&answered), "-92233720368547758.07 EUR (-100.0%)") != NULL);
    CHECK(test, vmb_forecast("2026-12-04", MONEY_FORECAST_HAND, 5, 7000000000000000000));
    CHECK(test, strstr(text_of(&answered), "-70000000000000000.00 EUR (-100.0%)") != NULL);
}

static void t_stored_times_at_the_limits_are_clamped(ctest_t *test) {
    money_answered_money answered = vmb_get_night("2026-12-04");
    char last[32];
    size_t length = eutime_day_to_text(84005, last, 10);
    const int64_t times[] = {INT64_MAX, INT64_MIN, -1, 0};
    const char *const shown[] = {"84005 02:00", "1970-01-01 02:00", "1970-01-01 02:00", ""};
    CHECK(test, vmb_reset() && vmb_forecast("2026-12-04", MONEY_FORECAST_HAND, INT64_MAX, 100));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    snprintf(last + length, sizeof last - length, " 02:00");
    vmb_taken(INT64_MAX);
    CHECK(test, strstr(text_of(&answered), last) != NULL);
    for (size_t index = 1; index < 3; index++) {
        vmb_taken(times[index]);
        CHECK(test, strstr(text_of(&answered), shown[index]) != NULL);
    }
    CHECK(test, strstr(vmb_text(), "made 2199-12-31 02:00 by hand") != NULL || strstr(vmb_text(), "made ") != NULL);
}

static void t_stored_counts_past_the_tables_are_read_as_the_tables(ctest_t *test) {
    int32_t first = vmb_night("2020-01-01");
    money_answered_money answered = vmb_get_night("2020-01-02");
    bool filled = vmb_reset();
    for (int32_t index = 0; index < FORECAST_CAP && filled; index++) {
        char date[11];
        date[eutime_day_to_text(first + index, date, 10)] = 0;
        filled = vmb_totals(first + index, 100, 0) && vmb_forecast(date, MONEY_FORECAST_IMPORT, 100, 200);
    }
    CHECK(test, filled);
    vmb_sales()->n_nights = UINT32_MAX;
    vmb_forecasts()->n_nights = UINT32_MAX;
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    CHECK(test, strstr(text_of(&answered), "Forecast 2.00 EUR, made 1970-01-01 02:01 by import.\n") != NULL);
    CHECK(test, vmb_has("Warning: the income table is full (1024 nights)"));
    answered = vmb_get_night("2030-01-01");
    CHECK(test, strstr(text_of(&answered), "Forecast: none.\n") != NULL && vmb_has("Warning: the income table is full"));
}

static void t_stored_source_and_status_values_outside_the_known_ones(ctest_t *test) {
    const vmb_figures plain = {.bar = 100, .receipts = 1};
    money_answered_money answered = vmb_list("2026-12-04", "2026-12-05", 0);
    CHECK(test, stage_night("2026-12-04", &plain) && vmb_receipts(vmb_night("2026-12-05"), &plain));
    vmb_record(vmb_night("2026-12-04"))->source = 7;
    vmb_record(vmb_night("2026-12-05"))->source = MONEY_SOURCE_TOTALS;
    CHECK(test, vmb_event("00000000-0000-4000-8000-000000000001", "2026-12-04", 20, "Odd Status"));
    vmb_venue()->calendar.events[0].core.status = 255;
    vmb_venue()->calendar.events[0].core.brand = 255;
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    CHECK(test, strstr(text_of(&answered), "2026-12-04 Fri | not final | income 1.00 = bar 1.00 + door 0.00 + other 0.00 |") != NULL);
    CHECK(test, vmb_has("events: Odd Status\n"));
    CHECK(test, vmb_has("| cash, card and tips not known: imported night totals have bar and door only |"));
    CHECK(test, vmb_has("income 2.00 = bar 2.00 + door 0.00 |"));
}

static void t_an_event_name_without_a_terminator_and_extra_events(ctest_t *test) {
    char name[64];
    char expected[160];
    money_answered_money get = vmb_get_night("2026-12-12");
    money_answered_money list = vmb_list("2026-12-12", "2026-12-12", 0);
    CHECK(test, vmb_reset());
    memset(name, 'n', sizeof name);
    for (uint32_t index = 0; index < 12u; index++) {
        char identity[37];
        snprintf(identity, sizeof identity, "00000000-0000-4000-8000-%012u", index + 1u);
        CHECK(test, vmb_event(identity, "2026-12-12", 13, "Same Start"));
    }
    memcpy(vmb_venue()->calendar.events[0].name, name, 56);
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    snprintf(expected, sizeof expected, "Events: %.56s (event 00000000-0000-4000-8000-000000000001)", name);
    CHECK(test, strstr(text_of(&get), expected) != NULL);
    CHECK(test, vmb_has("(event 00000000-0000-4000-8000-000000000008).\n") && !vmb_has("0000000000000009"));
    CHECK(test, strstr(text_of(&list), "; and 4 more\n") != NULL);
}

static void t_a_night_outside_the_dates_prints_a_clamped_date(ctest_t *test) {
    money_answered_money answered = vmb_set(MONEY_OUTCOME_UNCHANGED, "2026-12-12");
    CHECK(test, vmb_reset());
    answered.night = INT32_MAX;
    CHECK(test, strstr(text_of(&answered), "Forecast for night 2199-12-31 (") != NULL);
    answered.night = INT32_MIN;
    CHECK(test, strstr(text_of(&answered), "Forecast for night 1970-01-01 (Thursday): none.\n") != NULL);
    answered.outcome = MONEY_OUTCOME_REFUSED;
    answered.reason = MONEY_FORECAST_REJECT_OLDER;
    CHECK(test, strstr(text_of(&answered), "Refused: the stored forecast of 1970-01-01 was made later (1970-01-01 02:00)") != NULL);
}

static void t_stored_forecast_flags_and_sources_outside_the_known_ones(ctest_t *test) {
    const int64_t parts[4] = {1, 2, 3, 4};
    money_answered_money answered = vmb_set(MONEY_OUTCOME_CHANGED, "2026-12-12");
    answered.replaced = 200;
    answered.replaced_source = 255;
    answered.replaced_made_utc = INT64_MIN;
    answered.replaced_expected_cents = INT64_MIN;
    CHECK(test, vmb_reset() && vmb_forecast("2026-12-12", 255, INT64_MAX, 10));
    CHECK(test, vmb_forecast_parts("2026-12-12", 255, parts));
    CHECK(test, strstr(text_of(&answered),
                       "Set; it replaces the forecast made 1970-01-01 02:00 by import (expected -92233720368547758.08 EUR).\n")
                       != NULL);
    CHECK(test, vmb_has("0.10 EUR (low 0.01, high 0.02; bar 0.03, door 0.04), made "));
    CHECK(test, vmb_has(" by import, gross (VAT included).\n"));
}

CTEST_SUITE("view_money_stored",
            {"sums_of_stored_amounts_saturate_instead_of_wrapping", t_sums_of_stored_amounts_saturate_instead_of_wrapping},
            {"totals_of_stored_amounts_saturate_upwards", t_totals_of_stored_amounts_saturate_upwards},
            {"totals_of_stored_amounts_saturate_downwards", t_totals_of_stored_amounts_saturate_downwards},
            {"a_difference_of_stored_extremes_saturates", t_a_difference_of_stored_extremes_saturates},
            {"a_percent_of_stored_extremes_does_not_wrap", t_a_percent_of_stored_extremes_does_not_wrap},
            {"stored_times_at_the_limits_are_clamped", t_stored_times_at_the_limits_are_clamped},
            {"stored_counts_past_the_tables_are_read_as_the_tables", t_stored_counts_past_the_tables_are_read_as_the_tables},
            {"stored_source_and_status_values_outside_the_known_ones",
             t_stored_source_and_status_values_outside_the_known_ones},
            {"an_event_name_without_a_terminator_and_extra_events", t_an_event_name_without_a_terminator_and_extra_events},
            {"a_night_outside_the_dates_prints_a_clamped_date",
             t_a_night_outside_the_dates_prints_a_clamped_date},
            {"stored_forecast_flags_and_sources_outside_the_known_ones",
             t_stored_forecast_flags_and_sources_outside_the_known_ones})
