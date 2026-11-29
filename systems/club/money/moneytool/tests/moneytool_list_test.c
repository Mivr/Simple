#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/moneytool/tests/mtfx.h"

enum { BUDGET = 24000, LONG_NIGHTS = 62, EVENTS_PER_LONG_NIGHT = 5 };

static char g_first[32768];

static void t_week_lists_nights_with_income_forecast_or_event_and_totals(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-08", 12, 0)));
    CHECK(t, mtfx_example_week());
    CHECK(t, mtfx_taken(mtfx_night_end("2026-12-05")));
    CHECK_EQ_STR(
        t, mtfx_call("list_income", "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-10\"}", &is_error),
        "3 nights from 2026-12-04 to 2026-12-10 with income, a forecast or an event. Amounts in EUR, gross (VAT "
        "included); income does not include tips.\n"
        "2026-12-04 Fri | final | income 1320.50 = bar 1010.50 + door 310.00 + other 0.00 | cash 400.00, card 958.10, "
        "other 0.00 | tips 37.60 | receipts 118, voided 2 | forecast 1200.00, diff +120.50 (+10.0%) | events: Friday "
        "Session\n"
        "2026-12-05 Sat | final | income 1520.40 = bar 1180.40 + door 340.00 + other 0.00 | cash 410.00, card "
        "1153.20, other 0.00 | tips 42.80 | receipts 131, voided 3, open 2 | forecast 1400.00, diff +120.40 (+8.6%) | "
        "events: Deep Frequencies\n"
        "2026-12-10 Thu | not started | no income | forecast 600.00 | events: Vinyl Thursday\n"
        "Totals over 3 nights: income 2840.90 = bar 2190.90 + door 650.00 + other 0.00 | cash 810.00, card 2111.30, "
        "other 0.00 | tips 80.40 | receipts 249, voided 5 | forecast 2600.00 vs income 2840.90, diff +240.90 (+9.3%) "
        "over 2 nights with a forecast.\n"
        "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.\n");
    CHECK(t, !is_error);
}

static void t_empty_range_writes_only_the_count_line(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-08", 12, 0)));
    CHECK(t, mtfx_example_week());
    CHECK_EQ_STR(t, mtfx_call("list_income", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\"}", &is_error),
                 "0 nights from 2026-11-01 to 2026-11-30 with income, a forecast or an event. Amounts in EUR, gross "
                 "(VAT included); income does not include tips.\n");
    CHECK(t, !is_error);
}

static void t_sixty_two_nights_are_accepted_and_sixty_three_refused(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-08", 12, 0)));
    CHECK(t, mtfx_example_week());
    CHECK(t, strncmp(mtfx_call("list_income", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2027-01-01\"}", &is_error),
                     "3 nights from 2026-11-01 to 2027-01-01 ", 39) == 0);
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, mtfx_call("list_income", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2027-01-02\"}", &is_error),
                 "from_date, to_date: the range holds 63 nights; at most 62.\n");
    CHECK(t, is_error);
}

static void t_running_nights_without_forecast_are_counted_as_not_final(ctest_t *t) {
    static const mtfx_receipt_t sale = {SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1000, 0, 0, 0};
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-21", 2, 0)));
    CHECK(t, mtfx_receipts(1, 2, "2026-12-19", &sale));
    CHECK(t, mtfx_receipts(3, 1, "2026-12-20", &sale));
    CHECK(t, mtfx_totals(mtfx_night("2025-03-14"), 70000, 28000));
    CHECK_EQ_STR(t, mtfx_call("list_income", "{\"from_date\":\"2026-12-19\",\"to_date\":\"2026-12-20\"}", &is_error),
                 "2 nights from 2026-12-19 to 2026-12-20 with income, a forecast or an event. Amounts in EUR, gross "
                 "(VAT included); income does not include tips.\n"
                 "2026-12-19 Sat | not final | income 20.00 = bar 0.00 + door 20.00 + other 0.00 | cash 20.00, card "
                 "0.00, other 0.00 | tips 0.00 | receipts 2, voided 0 | forecast none | no events\n"
                 "2026-12-20 Sun | not final | income 10.00 = bar 0.00 + door 10.00 + other 0.00 | cash 10.00, card "
                 "0.00, other 0.00 | tips 0.00 | receipts 1, voided 0 | forecast none | no events\n"
                 "Totals over 2 nights: income 30.00 = bar 0.00 + door 30.00 + other 0.00 | cash 30.00, card 0.00, "
                 "other 0.00 | tips 0.00 | receipts 3, voided 0 | no forecast to compare.\n"
                 "2 of these nights are not final.\n"
                 "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                 "included.\n");
}

static void t_imported_night_line_has_bar_and_door_only(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-21", 2, 0)));
    CHECK(t, mtfx_totals(mtfx_night("2025-03-14"), 70000, 28000));
    CHECK_EQ_STR(t, mtfx_call("list_income", "{\"from_date\":\"2025-03-14\",\"to_date\":\"2025-03-14\"}", &is_error),
                 "1 night from 2025-03-14 to 2025-03-14 with income, a forecast or an event. Amounts in EUR, gross "
                 "(VAT included); income does not include tips.\n"
                 "2025-03-14 Fri | imported | income 980.00 = bar 700.00 + door 280.00 | forecast none | no events\n"
                 "Totals over 1 night: income 980.00 = bar 700.00 + door 280.00 | cash, card and tips not known: "
                 "imported night totals have bar and door only | no forecast to compare.\n"
                 "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                 "included.\n");
}

static void t_imported_and_pos_nights_say_where_cash_card_and_tips_are_known(ctest_t *t) {
    static const mtfx_receipt_t sale = {SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1000, 0, 0, 0};
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-20", 2, 0)));
    CHECK(t, mtfx_totals(mtfx_night("2026-12-18"), 70000, 28000));
    CHECK(t, mtfx_receipts(1, 2, "2026-12-19", &sale));
    CHECK_EQ_STR(t, mtfx_call("list_income", "{\"from_date\":\"2026-12-18\",\"to_date\":\"2026-12-19\"}", &is_error),
                 "2 nights from 2026-12-18 to 2026-12-19 with income, a forecast or an event. Amounts in EUR, gross "
                 "(VAT included); income does not include tips.\n"
                 "2026-12-18 Fri | imported | income 980.00 = bar 700.00 + door 280.00 | forecast none | no events\n"
                 "2026-12-19 Sat | not final | income 20.00 = bar 0.00 + door 20.00 + other 0.00 | cash 20.00, card "
                 "0.00, other 0.00 | tips 0.00 | receipts 2, voided 0 | forecast none | no events\n"
                 "Totals over 2 nights: income 1000.00 = bar 700.00 + door 300.00 + other 0.00 | cash 20.00, card "
                 "0.00, other 0.00 | tips 0.00 | receipts 2, voided 0 on the 1 night with POS receipts; cash, card and "
                 "tips not known for the 1 imported night | no forecast to compare.\n"
                 "1 of these nights is not final.\n"
                 "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                 "included.\n");
    CHECK(t, !is_error);
}

static void t_forecasts_of_nights_not_started_are_summed_not_called_missing(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-08", 12, 0)));
    CHECK(t, mtfx_example_week());
    CHECK_EQ_STR(t, mtfx_call("list_income", "{\"from_date\":\"2026-12-09\",\"to_date\":\"2026-12-10\"}", &is_error),
                 "1 night from 2026-12-09 to 2026-12-10 with income, a forecast or an event. Amounts in EUR, gross "
                 "(VAT included); income does not include tips.\n"
                 "2026-12-10 Thu | not started | no income | forecast 600.00 | events: Vinyl Thursday\n"
                 "Totals over 1 night: income 0.00 = bar 0.00 + door 0.00 + other 0.00 | cash 0.00, card 0.00, other "
                 "0.00 | tips 0.00 | receipts 0, voided 0 | forecast 600.00 over 1 night not started yet; nothing to "
                 "compare yet.\n"
                 "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                 "included.\n");
    CHECK(t, !is_error);
}

static void t_more_than_four_events_name_four_and_count_the_rest(ctest_t *t) {
    static const char *const names[] = {"One", "Two", "Three", "Four", "Five", "Six"};
    static const char *const ids[] = {"00000000-0000-4000-8000-000000000011", "00000000-0000-4000-8000-000000000012",
                                      "00000000-0000-4000-8000-000000000013", "00000000-0000-4000-8000-000000000014",
                                      "00000000-0000-4000-8000-000000000015", "00000000-0000-4000-8000-000000000016"};
    bool is_error = true, filled = true;
    int32_t at;
    CHECK(t, mtfx_open(mtfx_local("2026-12-01", 12, 0)));
    for (at = 0; at < 6; at++) filled = filled && mtfx_event(ids[at], "2026-12-12", 13 + at, 1, names[at], at == 1 ? 3 : 1);
    CHECK(t, filled);
    CHECK_EQ_STR(t, mtfx_call("list_income", "{\"from_date\":\"2026-12-12\",\"to_date\":\"2026-12-12\"}", &is_error),
                 "1 night from 2026-12-12 to 2026-12-12 with income, a forecast or an event. Amounts in EUR, gross "
                 "(VAT included); income does not include tips.\n"
                 "2026-12-12 Sat | not started | no income | forecast none | events: One; Two, cancelled; Three; Four; "
                 "and 2 more\n"
                 "Totals over 1 night: income 0.00 = bar 0.00 + door 0.00 + other 0.00 | cash 0.00, card 0.00, other "
                 "0.00 | tips 0.00 | receipts 0, voided 0 | no forecast to compare.\n"
                 "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                 "included.\n");
}

static bool fill_long_night(int32_t night, uint32_t index) {
    static const mtfx_receipt_t sale = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1234, 5678, 90, 12};
    char date[11], id[37], name[57];
    uint32_t at;
    bool filled;
    date[eutime_day_to_text(night, date, 10)] = 0;
    filled = mtfx_receipts(index * 10u + 1u, 1, date, &sale) &&
             mtfx_forecast(date, FORECAST_SOURCE_IMPORT, mtfx_local("2026-12-01", 9, 0), 5000, 0, NULL);
    for (at = 0; at < EVENTS_PER_LONG_NIGHT && filled; at++) {
        snprintf(id, sizeof id, "00000000-0000-4000-8000-%012u", index * 10u + at);
        snprintf(name, sizeof name, "Night %02u event %u with a long invented name for budgets", index, at);
        filled = mtfx_event(id, date, (int32_t)(13u + at), 1, name, 1);
    }
    return filled;
}

static bool fill_long_range(void) {
    int32_t first = mtfx_night("2027-01-01");
    uint32_t index;
    for (index = 0; index < LONG_NIGHTS; index++) {
        if (!fill_long_night(first + (int32_t)index, index)) return false;
    }
    return mtfx_taken(mtfx_night_end("2027-03-03"));
}

static size_t count_lines_starting(const char *text, const char *prefix) {
    size_t count = 0, len = strlen(prefix);
    const char *line = text;
    while (line != NULL && *line != 0) {
        if (strncmp(line, prefix, len) == 0) count++;
        line = strchr(line, '\n');
        if (line != NULL) line++;
    }
    return count;
}

static void t_long_range_stops_within_the_budget_and_offset_continues(ctest_t *t) {
    static const char args[] = "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-03-03\"}";
    char continuation[128], tail[96];
    size_t first_shown, second_shown;
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2027-03-10", 12, 0)));
    CHECK(t, fill_long_range());
    memcpy(g_first, mtfx_call("list_income", args, &is_error), mtfx_text_len() + 1u);
    CHECK(t, !is_error);
    CHECK(t, strlen(g_first) <= BUDGET);
    first_shown = count_lines_starting(g_first, "2027-");
    CHECK(t, first_shown > 0 && first_shown < LONG_NIGHTS);
    snprintf(tail, sizeof tail, "%zu more nights not shown; call again with offset %zu to see them.\n",
             LONG_NIGHTS - first_shown, first_shown);
    CHECK_EQ_STR(t, g_first + strlen(g_first) - strlen(tail), tail);
    CHECK(t, strstr(g_first, "Totals over 62 nights: income 4333.80 = bar 4333.80 + door 0.00 + other 0.00") != NULL);
    snprintf(continuation, sizeof continuation,
             "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-03-03\",\"offset\":%zu}", first_shown);
    second_shown = count_lines_starting(mtfx_call("list_income", continuation, &is_error), "2027-");
    CHECK_EQ_U64(t, first_shown + second_shown, LONG_NIGHTS);
    CHECK(t, strstr(mtfx_call("list_income", continuation, &is_error), "not shown") == NULL);
    CHECK(t, strstr(mtfx_call("list_income", continuation, &is_error), "Totals over 62 nights") != NULL);
}

CTEST_SUITE("moneytool_list",
            {"week_lists_nights_with_income_forecast_or_event_and_totals",
             t_week_lists_nights_with_income_forecast_or_event_and_totals},
            {"empty_range_writes_only_the_count_line", t_empty_range_writes_only_the_count_line},
            {"sixty_two_nights_are_accepted_and_sixty_three_refused",
             t_sixty_two_nights_are_accepted_and_sixty_three_refused},
            {"running_nights_without_forecast_are_counted_as_not_final",
             t_running_nights_without_forecast_are_counted_as_not_final},
            {"imported_night_line_has_bar_and_door_only", t_imported_night_line_has_bar_and_door_only},
            {"imported_and_pos_nights_say_where_cash_card_and_tips_are_known",
             t_imported_and_pos_nights_say_where_cash_card_and_tips_are_known},
            {"forecasts_of_nights_not_started_are_summed_not_called_missing",
             t_forecasts_of_nights_not_started_are_summed_not_called_missing},
            {"more_than_four_events_name_four_and_count_the_rest",
             t_more_than_four_events_name_four_and_count_the_rest},
            {"long_range_stops_within_the_budget_and_offset_continues",
             t_long_range_stops_within_the_budget_and_offset_continues})
