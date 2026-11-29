#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/moneytool/tests/mtfx.h"

static const char saturday_lines[] =
    "Events: Deep Frequencies (event 3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10).\n";

static const char saturday_money[] =
    "1520.40 EUR (gross, VAT included; tips not included): bar 1180.40, door 340.00, other 0.00.\n"
    "Paid 1563.20 EUR: cash 410.00, card 1153.20, other 0.00; this includes tips 42.80.\n"
    "Tips 42.80 EUR: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.\n"
    "Receipts 131, refunds 0, voided 3.\n"
    "Open receipts, not counted until completed: 2, paid 18.50 EUR.\n"
    "Forecast 1400.00 EUR (low 1100.00, high 1700.00; bar 1050.00, door 350.00), made 2026-12-01 11:30 by import.\n";

static const char saturday_difference[] =
    "+120.40 EUR (+8.6%); bar +130.40 EUR (+12.4%); door -10.00 EUR (-2.9%).\n";

static char g_expected[4096];
static char g_first[4096];

static const char *joined(const char *const *parts, size_t n) {
    size_t at, used = 0;
    g_expected[0] = 0;
    for (at = 0; at < n; at++) {
        size_t len = strlen(parts[at]);
        if (used + len >= sizeof g_expected) return "(expected text too long)";
        memcpy(g_expected + used, parts[at], len + 1u);
        used += len;
    }
    return g_expected;
}

static bool open_week(int64_t now) {
    return mtfx_open(now) && mtfx_example_week();
}

static const char *saturday(bool *is_error) {
    return mtfx_call("get_night_income", "{\"date\":\"2026-12-05\"}", is_error);
}

static void t_final_night_shows_registers_payments_tips_voids_open_forecast(ctest_t *t) {
    static const char *const parts[] = {"Night 2026-12-05 (Saturday): final.\n", saturday_lines, "Income ",
                                        saturday_money, "Difference to expected: ", saturday_difference};
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-08", 12, 0)));
    CHECK(t, mtfx_taken(mtfx_night_end("2026-12-05")));
    CHECK_EQ_STR(t, saturday(&is_error), joined(parts, 6));
    CHECK(t, !is_error);
}

static void t_event_id_and_date_give_the_same_night(ctest_t *t) {
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-08", 12, 0)));
    CHECK(t, mtfx_taken(mtfx_night_end("2026-12-05")));
    memcpy(g_first, saturday(&is_error), mtfx_text_len() + 1u);
    CHECK_EQ_STR(t, mtfx_call("get_night_income", "{\"event_id\":\"3F1E9A52-7C4B-4D2E-9A61-0B5C8D7E2F10\"}", &is_error),
                 g_first);
    CHECK(t, !is_error);
    CHECK(t, strlen(g_first) > 100u);
}

static void t_running_night_is_not_final_and_says_so_far(ctest_t *t) {
    static const char *const parts[] = {
        "Night 2026-12-05 (Saturday): not final, receipts taken in up to 2026-12-06 03:12; the night ends 2026-12-06 "
        "12:00.\n",
        saturday_lines, "Income so far ", saturday_money, "Difference to expected so far: ", saturday_difference};
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-06", 3, 20)));
    CHECK(t, mtfx_taken(mtfx_local("2026-12-06", 3, 12)));
    CHECK_EQ_STR(t, saturday(&is_error), joined(parts, 6));
    CHECK(t, !is_error);
}

static void t_a_mark_at_the_end_of_the_night_makes_it_final(ctest_t *t) {
    static const char running[] =
        "Night 2026-12-05 (Saturday): not final, receipts taken in up to 2026-12-06 11:59; the night ended "
        "2026-12-06 12:00.\n";
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-06", 12, 30)));
    CHECK(t, mtfx_taken(mtfx_night_end("2026-12-05") - 1));
    CHECK(t, strncmp(saturday(&is_error), running, sizeof running - 1u) == 0);
    CHECK(t, mtfx_taken(mtfx_night_end("2026-12-05")));
    CHECK(t, strncmp(saturday(&is_error), "Night 2026-12-05 (Saturday): final.\n", 36) == 0);
}

static void t_receipts_but_no_mark_say_they_are_still_being_taken_in(ctest_t *t) {
    static const char expected[] =
        "Night 2026-12-05 (Saturday): not final, the receipts are still being taken in; the night ends 2026-12-06 "
        "12:00.\n";
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-06", 2, 0)));
    CHECK(t, strncmp(saturday(&is_error), expected, sizeof expected - 1u) == 0);
    CHECK(t, strstr(saturday(&is_error), "Receipts 131,") != NULL);
    CHECK(t, strstr(saturday(&is_error), "no receipts taken in yet") == NULL);
}

static void t_an_ended_night_with_receipts_but_no_mark_says_it_ended(ctest_t *t) {
    static const char expected[] =
        "Night 2026-12-05 (Saturday): not final, the receipts are still being taken in; the night ended 2026-12-06 "
        "12:00.\n";
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-08", 23, 50)));
    CHECK(t, strncmp(saturday(&is_error), expected, sizeof expected - 1u) == 0);
    CHECK(t, !is_error);
}

static void t_night_without_receipts_or_mark_has_nothing_taken_in_yet(ctest_t *t) {
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-07", 13, 0)));
    CHECK_EQ_STR(t, mtfx_call("get_night_income", "{\"date\":\"2026-12-07\"}", &is_error),
                 "Night 2026-12-07 (Monday): not final, no receipts taken in yet; the night ends 2026-12-08 12:00.\n"
                 "Events: none in the calendar.\n"
                 "No income recorded.\n"
                 "Forecast: none.\n");
    CHECK(t, !is_error);
}

static void t_imported_night_has_bar_and_door_only(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-08", 12, 0)));
    CHECK(t, mtfx_totals(mtfx_night("2025-03-14"), 70000, 28000));
    CHECK_EQ_STR(t, mtfx_call("get_night_income", "{\"date\":\"2025-03-14\"}", &is_error),
                 "Night 2025-03-14 (Friday): final, from imported night totals (bar and door only, no tips).\n"
                 "Events: none in the calendar.\n"
                 "Income 980.00 EUR (gross, VAT included): bar 700.00, door 280.00.\n"
                 "Forecast: none.\n");
    CHECK(t, !is_error);
}

static void t_past_night_without_anything_is_final_with_no_receipts(ctest_t *t) {
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-11", 12, 0)));
    CHECK(t, mtfx_taken(mtfx_night_end("2026-12-09")));
    CHECK_EQ_STR(t, mtfx_call("get_night_income", "{\"date\":\"2026-12-09\"}", &is_error),
                 "Night 2026-12-09 (Wednesday): final, no receipts.\n"
                 "Events: none in the calendar.\n"
                 "No income recorded.\n"
                 "Forecast: none.\n");
    CHECK(t, !is_error);
}

static void t_future_night_is_not_started_and_shows_no_difference(ctest_t *t) {
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-08", 12, 0)));
    CHECK(t, mtfx_taken(mtfx_night_end("2026-12-05")));
    CHECK_EQ_STR(t, mtfx_call("get_night_income", "{\"date\":\"2026-12-10\"}", &is_error),
                 "Night 2026-12-10 (Thursday): not started; it starts 2026-12-10 12:00.\n"
                 "Events: Vinyl Thursday (event c7d94e21-0b6a-4f58-a3e2-91f05d8b6c4a).\n"
                 "No income recorded.\n"
                 "Forecast 600.00 EUR, made 2026-12-01 11:30 by import.\n");
}

static void t_a_started_night_without_income_compares_zero_with_the_forecast(ctest_t *t) {
    bool is_error = true;
    CHECK(t, open_week(mtfx_local("2026-12-10", 22, 0)));
    CHECK(t, mtfx_taken(mtfx_local("2026-12-10", 21, 50)));
    CHECK_EQ_STR(t, mtfx_call("get_night_income", "{\"date\":\"2026-12-10\"}", &is_error),
                 "Night 2026-12-10 (Thursday): not final, receipts taken in up to 2026-12-10 21:50; the night ends "
                 "2026-12-11 12:00.\n"
                 "Events: Vinyl Thursday (event c7d94e21-0b6a-4f58-a3e2-91f05d8b6c4a).\n"
                 "No income recorded.\n"
                 "Forecast 600.00 EUR, made 2026-12-01 11:30 by import.\n"
                 "Difference to expected so far: -600.00 EUR (-100.0%).\n");
}

static void t_several_events_are_listed_in_start_order_cancelled_and_unnamed(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-20", 12, 0)));
    CHECK(t, mtfx_event("00000000-0000-4000-8000-000000000003", "2026-12-12", 23, 5, "Late Room", 1));
    CHECK(t, mtfx_event("00000000-0000-4000-8000-000000000001", "2026-12-12", 14, 3, "Afternoon Tea Dance", 3));
    CHECK(t, mtfx_event("00000000-0000-4000-8000-000000000002", "2026-12-12", 19, 2, "", 1));
    CHECK(t, mtfx_taken(mtfx_night_end("2026-12-12")));
    CHECK_EQ_STR(t, mtfx_call("get_night_income", "{\"date\":\"2026-12-12\"}", &is_error),
                 "Night 2026-12-12 (Saturday): final, no receipts.\n"
                 "Events: Afternoon Tea Dance (event 00000000-0000-4000-8000-000000000001, cancelled), (no name) "
                 "(event 00000000-0000-4000-8000-000000000002), Late Room (event "
                 "00000000-0000-4000-8000-000000000003).\n"
                 "No income recorded.\n"
                 "Forecast: none.\n");
}

static void t_replaced_totals_line_appears_after_the_first_receipt(ctest_t *t) {
    static const mtfx_receipt_t sale = {SALES_REG_OTHER, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 0, 2500, 0};
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-20", 12, 0)));
    CHECK(t, mtfx_totals(mtfx_night("2026-12-13"), 90000, 10000));
    CHECK(t, mtfx_receipts(5, 1, "2026-12-13", &sale));
    CHECK(t, mtfx_taken(mtfx_night_end("2026-12-13")));
    CHECK_EQ_STR(t, mtfx_call("get_night_income", "{\"date\":\"2026-12-13\"}", &is_error),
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

static void t_refused_corrections_are_counted_on_their_night(ctest_t *t) {
    static const mtfx_receipt_t sale = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 500, 0, 0, 0};
    static const mtfx_receipt_t corrected = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 700, 0, 0, 0};
    static const char refused[] =
        "Refused corrections: 1 deliveries for receipts older than the kept window; the totals above may be off by "
        "them.\n";
    bool is_error = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-20", 12, 0)));
    CHECK(t, mtfx_receipts(1, 1, "2026-12-01", &sale));
    CHECK(t, mtfx_receipts(10, SALES_KEPT_CAP, "2026-12-02", &sale));
    CHECK(t, !mtfx_receipts(1, 1, "2026-12-01", &corrected));
    CHECK(t, strstr(mtfx_call("get_night_income", "{\"date\":\"2026-12-01\"}", &is_error), refused) != NULL);
    CHECK(t, strstr(mtfx_call("get_night_income", "{\"date\":\"2026-12-02\"}", &is_error), "Refused") == NULL);
}

static void t_full_income_table_adds_the_warning(ctest_t *t) {
    static const char warning[] =
        "Warning: the income table is full (1024 nights); receipts for new nights are refused.\n";
    int32_t first = mtfx_night("2020-01-01");
    int32_t at;
    bool is_error = true, filled = true;
    CHECK(t, mtfx_open(mtfx_local("2026-12-20", 12, 0)));
    for (at = 0; at < SALES_NIGHTS_CAP - 1; at++) filled = filled && mtfx_totals(first + at, 100, 0);
    CHECK(t, filled);
    CHECK(t, strstr(mtfx_call("get_night_income", "{\"date\":\"2020-01-01\"}", &is_error), "Warning") == NULL);
    CHECK(t, mtfx_totals(first + SALES_NIGHTS_CAP - 1, 100, 0));
    CHECK(t, strstr(mtfx_call("get_night_income", "{\"date\":\"2020-01-01\"}", &is_error), warning) != NULL);
    CHECK(t, strstr(mtfx_call("get_night_income", "{\"date\":\"2026-12-19\"}", &is_error), warning) != NULL);
}

CTEST_SUITE("moneytool_get", {"final_night_shows_registers_payments_tips_voids_open_forecast",
                              t_final_night_shows_registers_payments_tips_voids_open_forecast},
            {"event_id_and_date_give_the_same_night", t_event_id_and_date_give_the_same_night},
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
            {"replaced_totals_line_appears_after_the_first_receipt",
             t_replaced_totals_line_appears_after_the_first_receipt},
            {"refused_corrections_are_counted_on_their_night", t_refused_corrections_are_counted_on_their_night},
            {"full_income_table_adds_the_warning", t_full_income_table_adds_the_warning})
