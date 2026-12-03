#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/tests/view_money_bench.h"

enum { BUDGET = 24000, LONG_NIGHTS = 62, EVENTS_PER_LONG_NIGHT = 5 };

static const char tips_note[] =
    "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.\n";

static const char head_tail[] = " with income, a forecast or an event. Amounts in EUR, gross (VAT included); income does not include tips.\n";

static char expected_text[8192];

static const char *listed(const char *head, const char *body) {
    strcpy(expected_text, head);
    strcat(expected_text, head_tail);
    strcat(expected_text, body);
    strcat(expected_text, tips_note);
    return expected_text;
}

static const char *list_text(const char *from_date, const char *to_date, bool *is_error) {
    money_answered_money answered = vmb_list(from_date, to_date, 0);
    return vmb_run(&answered, is_error);
}

static bool week_at(const char *date, int32_t hour) {
    bool ready = vmb_reset() && vmb_example_week();
    vmb_set_now(vmb_local(date, hour, 0));
    return ready;
}

static void t_week_lists_nights_with_income_forecast_or_event_and_totals(ctest_t *test) {
    bool is_error = true;
    CHECK(test, week_at("2026-12-08", 12));
    vmb_taken(vmb_night_end("2026-12-05"));
    CHECK_EQ_STR(
        test, list_text("2026-12-04", "2026-12-10", &is_error),
        listed("3 nights from 2026-12-04 to 2026-12-10",
               "2026-12-04 Fri | final | income 1320.50 = bar 1010.50 + door 310.00 + other 0.00 | cash 400.00, card "
               "958.10, other 0.00 | tips 37.60 | receipts 118, voided 2 | forecast 1200.00, diff +120.50 (+10.0%) | "
               "events: Friday Session\n"
               "2026-12-05 Sat | final | income 1520.40 = bar 1180.40 + door 340.00 + other 0.00 | cash 410.00, card "
               "1153.20, other 0.00 | tips 42.80 | receipts 131, voided 3, open 2 | forecast 1400.00, diff +120.40 "
               "(+8.6%) | events: Deep Frequencies\n"
               "2026-12-10 Thu | not started | no income | forecast 600.00 | events: Vinyl Thursday\n"
               "Totals over 3 nights: income 2840.90 = bar 2190.90 + door 650.00 + other 0.00 | cash 810.00, card "
               "2111.30, other 0.00 | tips 80.40 | receipts 249, voided 5 | forecast 2600.00 vs income 2840.90, diff "
               "+240.90 (+9.3%) over 2 nights with a forecast.\n"));
    CHECK(test, !is_error);
}

static void t_empty_range_writes_only_the_count_line(ctest_t *test) {
    bool is_error = true;
    CHECK(test, week_at("2026-12-08", 12));
    CHECK_EQ_STR(test, list_text("2026-11-01", "2026-11-30", &is_error),
                 "0 nights from 2026-11-01 to 2026-11-30 with income, a forecast or an event. Amounts in EUR, gross "
                 "(VAT included); income does not include tips.\n");
    CHECK(test, !is_error);
}

static void t_sixty_two_nights_are_listed_and_sixty_three_answer_broken(ctest_t *test) {
    bool is_error = true;
    CHECK(test, week_at("2026-12-08", 12));
    CHECK(test, strncmp(list_text("2026-11-01", "2027-01-01", &is_error), "3 nights from 2026-11-01 to 2027-01-01 ",
                        39) == 0);
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, list_text("2026-11-01", "2027-01-02", &is_error), "the money data is not available.\n");
    CHECK(test, is_error);
}

static void t_running_nights_without_forecast_are_counted_as_not_final(ctest_t *test) {
    const vmb_figures two = {.door = 2000, .cash = 2000, .receipts = 2};
    const vmb_figures one = {.door = 1000, .cash = 1000, .receipts = 1};
    bool is_error = true;
    CHECK(test, vmb_reset() && vmb_receipts(vmb_night("2026-12-19"), &two) && vmb_receipts(vmb_night("2026-12-20"), &one));
    CHECK(test, vmb_totals(vmb_night("2025-03-14"), 70000, 28000));
    vmb_set_now(vmb_local("2026-12-21", 2, 0));
    CHECK_EQ_STR(test, list_text("2026-12-19", "2026-12-20", &is_error),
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

static void t_imported_night_line_has_bar_and_door_only(ctest_t *test) {
    bool is_error = true;
    CHECK(test, vmb_reset() && vmb_totals(vmb_night("2025-03-14"), 70000, 28000));
    vmb_set_now(vmb_local("2026-12-21", 2, 0));
    CHECK_EQ_STR(test, list_text("2025-03-14", "2025-03-14", &is_error),
                 "1 night from 2025-03-14 to 2025-03-14 with income, a forecast or an event. Amounts in EUR, gross "
                 "(VAT included); income does not include tips.\n"
                 "2025-03-14 Fri | imported | income 980.00 = bar 700.00 + door 280.00 | forecast none | no events\n"
                 "Totals over 1 night: income 980.00 = bar 700.00 + door 280.00 | cash, card and tips not known: "
                 "imported night totals have bar and door only | no forecast to compare.\n"
                 "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                 "included.\n");
}

static void t_imported_and_pos_nights_say_where_cash_card_and_tips_are_known(ctest_t *test) {
    const vmb_figures sale = {.door = 2000, .cash = 2000, .receipts = 2};
    bool is_error = true;
    CHECK(test, vmb_reset() && vmb_totals(vmb_night("2026-12-18"), 70000, 28000));
    CHECK(test, vmb_receipts(vmb_night("2026-12-19"), &sale));
    vmb_set_now(vmb_local("2026-12-20", 2, 0));
    CHECK_EQ_STR(test, list_text("2026-12-18", "2026-12-19", &is_error),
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
    CHECK(test, !is_error);
}

static void t_forecasts_of_nights_not_started_are_summed_not_called_missing(ctest_t *test) {
    bool is_error = true;
    CHECK(test, week_at("2026-12-08", 12));
    CHECK_EQ_STR(test, list_text("2026-12-09", "2026-12-10", &is_error),
                 "1 night from 2026-12-09 to 2026-12-10 with income, a forecast or an event. Amounts in EUR, gross "
                 "(VAT included); income does not include tips.\n"
                 "2026-12-10 Thu | not started | no income | forecast 600.00 | events: Vinyl Thursday\n"
                 "Totals over 1 night: income 0.00 = bar 0.00 + door 0.00 + other 0.00 | cash 0.00, card 0.00, other "
                 "0.00 | tips 0.00 | receipts 0, voided 0 | forecast 600.00 over 1 night not started yet; nothing to "
                 "compare yet.\n"
                 "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                 "included.\n");
    CHECK(test, !is_error);
}

static void t_more_than_four_events_name_four_and_count_the_rest(ctest_t *test) {
    static const char *const names[] = {"One", "Two", "Three", "Four", "Five", "Six"};
    static const char *const ids[] = {"00000000-0000-4000-8000-000000000011", "00000000-0000-4000-8000-000000000012",
                                      "00000000-0000-4000-8000-000000000013", "00000000-0000-4000-8000-000000000014",
                                      "00000000-0000-4000-8000-000000000015", "00000000-0000-4000-8000-000000000016"};
    bool is_error = true;
    bool filled = vmb_reset();
    for (int32_t index = 0; index < 6; index++) filled = filled && vmb_event(ids[index], "2026-12-12", 13 + index, names[index]);
    CHECK(test, filled && vmb_event_status(ids[1], 3));
    vmb_set_now(vmb_local("2026-12-01", 12, 0));
    CHECK_EQ_STR(test, list_text("2026-12-12", "2026-12-12", &is_error),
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
    static const vmb_figures sale = {.bar = 6990, .cash = 1234, .card = 5678, .other_payment = 90, .tips = 12, .receipts = 1};
    char date[11];
    char identity[37];
    char name[57];
    bool filled;
    date[eutime_day_to_text(night, date, 10)] = 0;
    filled = vmb_receipts(night, &sale) && vmb_forecast(date, MONEY_FORECAST_IMPORT, vmb_local("2026-12-01", 9, 0), 5000);
    for (uint32_t position = 0; position < EVENTS_PER_LONG_NIGHT && filled; position++) {
        snprintf(identity, sizeof identity, "00000000-0000-4000-8000-%012u", index * 10u + position);
        snprintf(name, sizeof name, "Night %02u event %u with a long invented name for budgets", index, position);
        filled = vmb_event(identity, date, (int32_t)(13u + position), name);
    }
    return filled;
}

static bool fill_long_range(void) {
    int32_t first = vmb_night("2027-01-01");
    bool filled = vmb_reset();
    for (uint32_t index = 0; index < LONG_NIGHTS && filled; index++) filled = fill_long_night(first + (int32_t)index, index);
    vmb_set_now(vmb_local("2027-03-10", 12, 0));
    vmb_taken(vmb_night_end("2027-03-03"));
    return filled;
}

static void t_long_range_stops_within_the_budget_and_offset_continues(ctest_t *test) {
    money_answered_money first = vmb_list("2027-01-01", "2027-03-03", 0);
    money_answered_money second = vmb_list("2027-01-01", "2027-03-03", 0);
    char tail[96];
    bool is_error = true;
    size_t first_shown;
    CHECK(test, fill_long_range());
    CHECK(test, strlen(vmb_run(&first, &is_error)) <= BUDGET && !is_error);
    first_shown = vmb_lines_starting("2027-");
    CHECK(test, first_shown > 0 && first_shown < LONG_NIGHTS);
    snprintf(tail, sizeof tail, "%zu more nights not shown; call again with offset %zu to see them.\n",
             LONG_NIGHTS - first_shown, first_shown);
    CHECK_EQ_STR(test, vmb_text() + vmb_text_bytes() - strlen(tail), tail);
    CHECK(test, vmb_has("Totals over 62 nights: income 4333.80 = bar 4333.80 + door 0.00 + other 0.00"));
    second.offset = (uint16_t)first_shown;
    (void)vmb_run(&second, &is_error);
    CHECK_EQ_U64(test, first_shown + vmb_lines_starting("2027-"), LONG_NIGHTS);
    CHECK(test, !vmb_has("not shown") && vmb_has("Totals over 62 nights"));
}

CTEST_SUITE("view_money_list",
            {"week_lists_nights_with_income_forecast_or_event_and_totals",
             t_week_lists_nights_with_income_forecast_or_event_and_totals},
            {"empty_range_writes_only_the_count_line", t_empty_range_writes_only_the_count_line},
            {"sixty_two_nights_are_listed_and_sixty_three_answer_broken",
             t_sixty_two_nights_are_listed_and_sixty_three_answer_broken},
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
