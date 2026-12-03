#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_money/tests/view_money_bench.h"

static const char saturday_lines[] = "Events: Deep Frequencies (event 3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10).\n";

static const char saturday_money[] =
    "1520.40 EUR (gross, VAT included; tips not included): bar 1180.40, door 340.00, other 0.00.\n"
    "Paid 1563.20 EUR: cash 410.00, card 1153.20, other 0.00; this includes tips 42.80.\n"
    "Tips 42.80 EUR: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.\n"
    "Receipts 131, refunds 0, voided 3.\n"
    "Open receipts, not counted until completed: 2, paid 18.50 EUR.\n"
    "Forecast 1400.00 EUR (low 1100.00, high 1700.00; bar 1050.00, door 350.00), made 2026-12-01 11:30 by import.\n";

static const char saturday_difference[] = "+120.40 EUR (+8.6%); bar +130.40 EUR (+12.4%); door -10.00 EUR (-2.9%).\n";

static char expected_text[4096];

static const char *joined(const char *const *parts, size_t count) {
    size_t used = 0;
    expected_text[0] = 0;
    for (size_t index = 0; index < count; index++) {
        size_t length = strlen(parts[index]);
        if (used + length >= sizeof expected_text) return "(expected text too long)";
        memcpy(expected_text + used, parts[index], length + 1u);
        used += length;
    }
    return expected_text;
}

static bool week_at(const char *date, int32_t hour, int32_t minute) {
    bool ready = vmb_reset() && vmb_example_week();
    vmb_set_now(vmb_local(date, hour, minute));
    return ready;
}

static const char *night_text(const char *date, bool *is_error) {
    money_answered_money answered = vmb_get_night(date);
    return vmb_run(&answered, is_error);
}

static void t_final_night_shows_registers_payments_tips_voids_open_forecast(ctest_t *test) {
    static const char *const parts[] = {"Night 2026-12-05 (Saturday): final.\n", saturday_lines, "Income ",
                                        saturday_money, "Difference to expected: ", saturday_difference};
    bool is_error = true;
    CHECK(test, week_at("2026-12-08", 12, 0));
    vmb_taken(vmb_night_end("2026-12-05"));
    CHECK_EQ_STR(test, night_text("2026-12-05", &is_error), joined(parts, 6));
    CHECK(test, !is_error);
}

static void t_running_night_is_not_final_and_says_so_far(ctest_t *test) {
    static const char *const parts[] = {
        "Night 2026-12-05 (Saturday): not final, receipts taken in up to 2026-12-06 03:12; the night ends 2026-12-06 "
        "12:00.\n",
        saturday_lines, "Income so far ", saturday_money, "Difference to expected so far: ", saturday_difference};
    bool is_error = true;
    CHECK(test, week_at("2026-12-06", 3, 20));
    vmb_taken(vmb_local("2026-12-06", 3, 12));
    CHECK_EQ_STR(test, night_text("2026-12-05", &is_error), joined(parts, 6));
    CHECK(test, !is_error);
}

static void t_a_mark_at_the_end_of_the_night_makes_it_final(ctest_t *test) {
    static const char running[] =
        "Night 2026-12-05 (Saturday): not final, receipts taken in up to 2026-12-06 11:59; the night ended "
        "2026-12-06 12:00.\n";
    bool is_error = true;
    CHECK(test, week_at("2026-12-06", 12, 30));
    vmb_taken(vmb_night_end("2026-12-05") - 1);
    CHECK(test, strncmp(night_text("2026-12-05", &is_error), running, sizeof running - 1u) == 0);
    vmb_taken(vmb_night_end("2026-12-05"));
    CHECK(test, strncmp(night_text("2026-12-05", &is_error), "Night 2026-12-05 (Saturday): final.\n", 36) == 0);
}

static void t_receipts_but_no_mark_say_they_are_still_being_taken_in(ctest_t *test) {
    static const char expected[] =
        "Night 2026-12-05 (Saturday): not final, the receipts are still being taken in; the night ends 2026-12-06 "
        "12:00.\n";
    bool is_error = true;
    CHECK(test, week_at("2026-12-06", 2, 0));
    CHECK(test, strncmp(night_text("2026-12-05", &is_error), expected, sizeof expected - 1u) == 0);
    CHECK(test, vmb_has("Receipts 131,"));
    CHECK(test, !vmb_has("no receipts taken in yet"));
}

static void t_an_ended_night_with_receipts_but_no_mark_says_it_ended(ctest_t *test) {
    static const char expected[] =
        "Night 2026-12-05 (Saturday): not final, the receipts are still being taken in; the night ended 2026-12-06 "
        "12:00.\n";
    bool is_error = true;
    CHECK(test, week_at("2026-12-08", 23, 50));
    CHECK(test, strncmp(night_text("2026-12-05", &is_error), expected, sizeof expected - 1u) == 0);
    CHECK(test, !is_error);
}

static void t_night_without_receipts_or_mark_has_nothing_taken_in_yet(ctest_t *test) {
    bool is_error = true;
    CHECK(test, week_at("2026-12-07", 13, 0));
    CHECK_EQ_STR(test, night_text("2026-12-07", &is_error),
                 "Night 2026-12-07 (Monday): not final, no receipts taken in yet; the night ends 2026-12-08 12:00.\n"
                 "Events: none in the calendar.\n"
                 "No income recorded.\n"
                 "Forecast: none.\n");
    CHECK(test, !is_error);
}

static void t_imported_night_has_bar_and_door_only(ctest_t *test) {
    bool is_error = true;
    CHECK(test, vmb_reset() && vmb_totals(vmb_night("2025-03-14"), 70000, 28000));
    vmb_set_now(vmb_local("2026-12-08", 12, 0));
    CHECK_EQ_STR(test, night_text("2025-03-14", &is_error),
                 "Night 2025-03-14 (Friday): final, from imported night totals (bar and door only, no tips).\n"
                 "Events: none in the calendar.\n"
                 "Income 980.00 EUR (gross, VAT included): bar 700.00, door 280.00.\n"
                 "Forecast: none.\n");
    CHECK(test, !is_error);
}

static void t_past_night_without_anything_is_final_with_no_receipts(ctest_t *test) {
    bool is_error = true;
    CHECK(test, week_at("2026-12-11", 12, 0));
    vmb_taken(vmb_night_end("2026-12-09"));
    CHECK_EQ_STR(test, night_text("2026-12-09", &is_error),
                 "Night 2026-12-09 (Wednesday): final, no receipts.\n"
                 "Events: none in the calendar.\n"
                 "No income recorded.\n"
                 "Forecast: none.\n");
    CHECK(test, !is_error);
}

static void t_future_night_is_not_started_and_shows_no_difference(ctest_t *test) {
    bool is_error = true;
    CHECK(test, week_at("2026-12-08", 12, 0));
    vmb_taken(vmb_night_end("2026-12-05"));
    CHECK_EQ_STR(test, night_text("2026-12-10", &is_error),
                 "Night 2026-12-10 (Thursday): not started; it starts 2026-12-10 12:00.\n"
                 "Events: Vinyl Thursday (event c7d94e21-0b6a-4f58-a3e2-91f05d8b6c4a).\n"
                 "No income recorded.\n"
                 "Forecast 600.00 EUR, made 2026-12-01 11:30 by import.\n");
}

static void t_a_started_night_without_income_compares_zero_with_the_forecast(ctest_t *test) {
    bool is_error = true;
    CHECK(test, week_at("2026-12-10", 22, 0));
    vmb_taken(vmb_local("2026-12-10", 21, 50));
    CHECK_EQ_STR(test, night_text("2026-12-10", &is_error),
                 "Night 2026-12-10 (Thursday): not final, receipts taken in up to 2026-12-10 21:50; the night ends "
                 "2026-12-11 12:00.\n"
                 "Events: Vinyl Thursday (event c7d94e21-0b6a-4f58-a3e2-91f05d8b6c4a).\n"
                 "No income recorded.\n"
                 "Forecast 600.00 EUR, made 2026-12-01 11:30 by import.\n"
                 "Difference to expected so far: -600.00 EUR (-100.0%).\n");
}

static void t_several_events_are_listed_in_start_order_cancelled_and_unnamed(ctest_t *test) {
    bool is_error = true;
    CHECK(test, vmb_reset());
    CHECK(test, vmb_event("00000000-0000-4000-8000-000000000003", "2026-12-12", 23, 5, "Late Room"));
    CHECK(test, vmb_event("00000000-0000-4000-8000-000000000001", "2026-12-12", 14, 3, "Afternoon Tea Dance"));
    CHECK(test, vmb_event("00000000-0000-4000-8000-000000000002", "2026-12-12", 19, 2, ""));
    CHECK(test, vmb_event_status("00000000-0000-4000-8000-000000000001", 3));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    vmb_taken(vmb_night_end("2026-12-12"));
    CHECK_EQ_STR(test, night_text("2026-12-12", &is_error),
                 "Night 2026-12-12 (Saturday): final, no receipts.\n"
                 "Events: Afternoon Tea Dance (event 00000000-0000-4000-8000-000000000001, cancelled), (no name) "
                 "(event 00000000-0000-4000-8000-000000000002), Late Room (event "
                 "00000000-0000-4000-8000-000000000003).\n"
                 "No income recorded.\n"
                 "Forecast: none.\n");
}

static void t_a_draft_event_is_not_an_event_of_the_night(ctest_t *test) {
    bool is_error = true;
    CHECK(test, vmb_reset() && vmb_draft("00000000-0000-4000-8000-000000000009", "Only A Name"));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    CHECK(test, strstr(night_text("2026-12-12", &is_error), "Events: none in the calendar.\n") != NULL);
}

static void t_replaced_totals_line_appears_after_the_first_receipt(ctest_t *test) {
    const vmb_figures sale = {.other_register = 2500, .other_payment = 2500, .receipts = 1};
    bool is_error = true;
    CHECK(test, vmb_reset() && vmb_receipts(vmb_night("2026-12-13"), &sale));
    vmb_record(vmb_night("2026-12-13"))->totals_dropped = 1;
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    vmb_taken(vmb_night_end("2026-12-13"));
    CHECK_EQ_STR(test, night_text("2026-12-13", &is_error),
                 "Night 2026-12-13 (Sunday): final.\n"
                 "Events: none in the calendar.\n"
                 "Income 25.00 EUR (gross, VAT included; tips not included): bar 0.00, door 0.00, other 25.00.\n"
                 "Paid 25.00 EUR: cash 0.00, card 0.00, other 25.00; this includes tips 0.00.\n"
                 "Tips 0.00 EUR: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not "
                 "included.\n"
                 "Receipts 1, refunds 0, voided 0.\n"
                 "Imported night totals for this night were replaced by POS receipts.\n"
                 "Forecast: none.\n");
}

static void t_refused_corrections_are_counted_on_their_night(ctest_t *test) {
    static const char refused[] =
        "Refused corrections: 1 deliveries for receipts older than the kept window; the totals above may be off by "
        "them.\n";
    const vmb_figures sale = {.bar = 500, .cash = 500, .receipts = 1, .refused = 1};
    const vmb_figures other = {.bar = 500, .cash = 500, .receipts = 4096};
    bool is_error = true;
    CHECK(test, vmb_reset() && vmb_receipts(vmb_night("2026-12-01"), &sale));
    CHECK(test, vmb_receipts(vmb_night("2026-12-02"), &other));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    CHECK(test, strstr(night_text("2026-12-01", &is_error), refused) != NULL);
    CHECK(test, strstr(night_text("2026-12-02", &is_error), "Refused") == NULL);
}

static void t_full_income_table_adds_the_warning(ctest_t *test) {
    static const char warning[] = "Warning: the income table is full (1024 nights); receipts for new nights are refused.\n";
    int32_t first = vmb_night("2020-01-01");
    bool is_error = true;
    bool filled = vmb_reset();
    for (int32_t index = 0; index < MONEY_SALES_SHARED_NIGHTS_CAP - 1; index++) filled = filled && vmb_totals(first + index, 100, 0);
    CHECK(test, filled);
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    CHECK(test, strstr(night_text("2020-01-01", &is_error), "Warning") == NULL);
    CHECK(test, vmb_totals(first + MONEY_SALES_SHARED_NIGHTS_CAP - 1, 100, 0));
    CHECK(test, strstr(night_text("2020-01-01", &is_error), warning) != NULL);
    CHECK(test, strstr(night_text("2026-12-19", &is_error), warning) != NULL);
}

CTEST_SUITE("view_money_get",
            {"final_night_shows_registers_payments_tips_voids_open_forecast",
             t_final_night_shows_registers_payments_tips_voids_open_forecast},
            {"running_night_is_not_final_and_says_so_far", t_running_night_is_not_final_and_says_so_far},
            {"a_mark_at_the_end_of_the_night_makes_it_final", t_a_mark_at_the_end_of_the_night_makes_it_final},
            {"receipts_but_no_mark_say_they_are_still_being_taken_in",
             t_receipts_but_no_mark_say_they_are_still_being_taken_in},
            {"an_ended_night_with_receipts_but_no_mark_says_it_ended",
             t_an_ended_night_with_receipts_but_no_mark_says_it_ended},
            {"night_without_receipts_or_mark_has_nothing_taken_in_yet",
             t_night_without_receipts_or_mark_has_nothing_taken_in_yet},
            {"imported_night_has_bar_and_door_only", t_imported_night_has_bar_and_door_only},
            {"past_night_without_anything_is_final_with_no_receipts",
             t_past_night_without_anything_is_final_with_no_receipts},
            {"future_night_is_not_started_and_shows_no_difference",
             t_future_night_is_not_started_and_shows_no_difference},
            {"a_started_night_without_income_compares_zero_with_the_forecast",
             t_a_started_night_without_income_compares_zero_with_the_forecast},
            {"several_events_are_listed_in_start_order_cancelled_and_unnamed",
             t_several_events_are_listed_in_start_order_cancelled_and_unnamed},
            {"a_draft_event_is_not_an_event_of_the_night", t_a_draft_event_is_not_an_event_of_the_night},
            {"replaced_totals_line_appears_after_the_first_receipt",
             t_replaced_totals_line_appears_after_the_first_receipt},
            {"refused_corrections_are_counted_on_their_night", t_refused_corrections_are_counted_on_their_night},
            {"full_income_table_adds_the_warning", t_full_income_table_adds_the_warning})
