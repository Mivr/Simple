#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/moneytool/tests/mtfx.h"

static const char example_args[] = "{\"date\":\"2026-12-12\",\"expected\":1450,\"low\":1200,\"bar\":1100,\"door\":350}";

static const char example_forecast[] =
    "Forecast for night 2026-12-12 (Saturday): 1450.00 EUR (low 1200.00; bar 1100.00, door 350.00), made 2026-12-02 "
    "16:03 by hand, gross (VAT included).\n";

static int64_t call_time(void) {
    return mtfx_local("2026-12-02", 16, 3) + 11;
}

static bool import_thirteen_hundred(void) {
    return mtfx_forecast("2026-12-12", FORECAST_SOURCE_IMPORT, mtfx_local("2026-12-01", 11, 30), 130000, 0, NULL);
}

static const char *set(const char *arguments, bool *is_error) {
    return mtfx_call("set_night_forecast", arguments, is_error);
}

static void t_first_forecast_of_a_night_is_set(ctest_t *t) {
    static char expected[512];
    bool is_error = true;
    CHECK(t, mtfx_open(call_time()));
    strcpy(expected, "Set.\n");
    strcat(expected, example_forecast);
    CHECK_EQ_STR(t, set(example_args, &is_error), expected);
    CHECK(t, !is_error);
}

static void t_an_imported_forecast_is_replaced_and_shown_once(ctest_t *t) {
    static char expected[512];
    bool is_error = true;
    CHECK(t, mtfx_open(call_time()));
    CHECK(t, import_thirteen_hundred());
    strcpy(expected, "Set; it replaces the forecast made 2026-12-01 11:30 by import (expected 1300.00 EUR).\n");
    strcat(expected, example_forecast);
    CHECK_EQ_STR(t, set(example_args, &is_error), expected);
    CHECK(t, !is_error);
    CHECK(t, strstr(mtfx_call("get_night_income", "{\"date\":\"2026-12-12\"}", &is_error), "1300.00") == NULL);
}

static void t_a_hand_forecast_is_replaced_by_a_later_one(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(call_time()));
    CHECK(t, !strncmp(set(example_args, &is_error), "Set.\n", 5));
    mtfx_set_now(call_time() + 3600);
    CHECK_EQ_STR(t, set("{\"date\":\"2026-12-12\",\"expected\":1500.5}", &is_error),
                 "Set; it replaces the forecast made 2026-12-02 16:03 by hand (expected 1450.00 EUR).\n"
                 "Forecast for night 2026-12-12 (Saturday): 1500.50 EUR, made 2026-12-02 17:03 by hand, gross (VAT "
                 "included).\n");
    CHECK(t, !is_error);
}

static void t_the_same_forecast_at_the_same_time_is_unchanged(ctest_t *t) {
    static char expected[512];
    bool is_error = true;
    CHECK(t, mtfx_open(call_time()));
    CHECK(t, !strncmp(set(example_args, &is_error), "Set.\n", 5));
    strcpy(expected, "Unchanged.\n");
    strcat(expected, example_forecast);
    CHECK_EQ_STR(t, set(example_args, &is_error), expected);
    CHECK(t, !is_error);
}

static void t_the_same_figures_called_later_are_unchanged_and_keep_their_time(ctest_t *t) {
    static char expected[512];
    bool is_error = true;
    CHECK(t, mtfx_open(call_time()));
    CHECK(t, !strncmp(set(example_args, &is_error), "Set.\n", 5));
    mtfx_set_now(call_time() + 3600);
    strcpy(expected, "Unchanged.\n");
    strcat(expected, example_forecast);
    CHECK_EQ_STR(t, set(example_args, &is_error), expected);
    CHECK(t, !is_error);
}

static void t_one_figure_different_called_later_is_set(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(call_time()));
    CHECK(t, !strncmp(set(example_args, &is_error), "Set.\n", 5));
    mtfx_set_now(call_time() + 3600);
    CHECK_EQ_STR(t, set("{\"date\":\"2026-12-12\",\"expected\":1450,\"low\":1200,\"bar\":1100,\"door\":349.99}",
                        &is_error),
                 "Set; it replaces the forecast made 2026-12-02 16:03 by hand (expected 1450.00 EUR).\n"
                 "Forecast for night 2026-12-12 (Saturday): 1450.00 EUR (low 1200.00; bar 1100.00, door 349.99), "
                 "made 2026-12-02 17:03 by hand, gross (VAT included).\n");
    CHECK(t, !is_error);
}

static void t_the_same_figures_by_hand_replace_an_import(ctest_t *t) {
    bool is_error = true;
    CHECK(t, mtfx_open(call_time()));
    CHECK(t, import_thirteen_hundred());
    CHECK_EQ_STR(t, set("{\"date\":\"2026-12-12\",\"expected\":1300}", &is_error),
                 "Set; it replaces the forecast made 2026-12-01 11:30 by import (expected 1300.00 EUR).\n"
                 "Forecast for night 2026-12-12 (Saturday): 1300.00 EUR, made 2026-12-02 16:03 by hand, gross (VAT "
                 "included).\n");
    CHECK(t, !is_error);
}

static void t_a_stored_forecast_made_later_refuses_the_call(ctest_t *t) {
    bool is_error = false;
    CHECK(t, mtfx_open(mtfx_local("2026-11-29", 15, 3) + 11));
    CHECK(t, import_thirteen_hundred());
    CHECK_EQ_STR(t, set(example_args, &is_error),
                 "Refused: the stored forecast of 2026-12-12 was made later (2026-12-01 11:30) than this call; nothing "
                 "changed.\n"
                 "Forecast for night 2026-12-12 (Saturday): 1300.00 EUR, made 2026-12-01 11:30 by import, gross (VAT "
                 "included).\n");
    CHECK(t, is_error);
}

static void t_a_full_table_refuses_a_new_night_and_still_replaces(ctest_t *t) {
    int32_t first = mtfx_night("2023-01-01");
    char date[11];
    int32_t at;
    bool is_error = false, filled = true;
    CHECK(t, mtfx_open(call_time()));
    for (at = 0; at < FORECAST_NIGHTS_CAP && filled; at++) {
        date[eutime_day_to_text(first + at, date, 10)] = 0;
        filled = mtfx_forecast(date, FORECAST_SOURCE_IMPORT, 1000, 100, 0, NULL);
    }
    CHECK(t, filled);
    CHECK_EQ_STR(t, set("{\"date\":\"2029-12-12\",\"expected\":10}", &is_error),
                 "Refused: the forecast table is full (1024 nights); nothing changed.\n"
                 "Forecast for night 2029-12-12 (Wednesday): none.\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, set("{\"date\":\"2023-01-01\",\"expected\":10}", &is_error),
                 "Set; it replaces the forecast made 1970-01-01 02:16 by import (expected 1.00 EUR).\n"
                 "Forecast for night 2023-01-01 (Sunday): 10.00 EUR, made 2026-12-02 16:03 by hand, gross (VAT "
                 "included).\n");
    CHECK(t, !is_error);
}

static void t_a_rejection_for_another_reason_names_its_code(ctest_t *t) {
    bool is_error = false;
    CHECK(t, mtfx_open(0));
    CHECK_EQ_STR(t, set("{\"date\":\"2026-12-12\",\"expected\":10}", &is_error),
                 "Refused: the forecast is not valid (reason 1); nothing changed.\n"
                 "Forecast for night 2026-12-12 (Saturday): none.\n");
    CHECK(t, is_error);
}

static club_submit_rc_t failing_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    (void)ctx;
    (void)command;
    (void)facts;
    (void)cap;
    *n_facts = 0;
    return CLUB_SUBMIT_FAILED;
}

static void t_a_failed_submit_is_not_set_and_changes_nothing(ctest_t *t) {
    club_env_t env;
    bool is_error = false;
    CHECK(t, mtfx_open(call_time()));
    env = mtfx_env();
    env.sink.submit = failing_submit;
    CHECK(t, mtfx_bind(&env));
    CHECK_EQ_STR(t, set(example_args, &is_error), "Not set: the change could not be recorded.\n");
    CHECK(t, is_error);
    env = mtfx_env();
    CHECK(t, mtfx_bind(&env));
    CHECK(t, strstr(mtfx_call("get_night_income", "{\"date\":\"2026-12-12\"}", &is_error), "Forecast: none.\n") != NULL);
}

static void check_expected(ctest_t *t, const char *arguments, const char *shown) {
    bool is_error = true;
    const char *text = set(arguments, &is_error);
    CHECK(t, !is_error);
    CHECK(t, strstr(text, shown) != NULL);
}

static void t_euro_amounts_parse_exactly_from_the_number_text(ctest_t *t) {
    CHECK(t, mtfx_open(call_time()));
    check_expected(t, "{\"date\":\"2026-12-12\",\"expected\":1450}", "(Saturday): 1450.00 EUR, made");
    check_expected(t, "{\"date\":\"2026-12-13\",\"expected\":1450.5}", "(Sunday): 1450.50 EUR, made");
    check_expected(t, "{\"date\":\"2026-12-14\",\"expected\":1450.50}", "(Monday): 1450.50 EUR, made");
    check_expected(t, "{\"date\":\"2026-12-15\",\"expected\":0.07}", "(Tuesday): 0.07 EUR, made");
    check_expected(t, "{\"date\":\"2026-12-16\",\"expected\":0}", "(Wednesday): 0.00 EUR, made");
    check_expected(t, "{\"date\":\"2026-12-17\",\"expected\":1000000}", "(Thursday): 1000000.00 EUR, made");
    check_expected(t, "{\"date\":\"2026-12-18\",\"expected\":1000000.00,\"high\":1000000}",
                   "(Friday): 1000000.00 EUR (high 1000000.00), made");
}

static void check_refused_amount(ctest_t *t, const char *arguments, const char *message) {
    bool is_error = false;
    CHECK_EQ_STR(t, set(arguments, &is_error), message);
    CHECK(t, is_error);
}

static void t_bad_euro_amounts_are_argument_errors(ctest_t *t) {
    static const char expected[] = "expected: give euro as a number from 0 to 1000000 with at most two decimals.\n";
    static const char low[] = "low: give euro as a number from 0 to 1000000 with at most two decimals.\n";
    CHECK(t, mtfx_open(call_time()));
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":1450.505}", expected);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":-1}", expected);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":-0}", expected);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":1e3}", expected);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":1.5E2}", expected);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":1000000.01}", expected);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":99999999999}", expected);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":\"1450\"}", expected);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":null}", expected);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":10,\"low\":true}", low);
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":10,\"high\":1.001}",
                         "high: give euro as a number from 0 to 1000000 with at most two decimals.\n");
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":10,\"bar\":[1]}",
                         "bar: give euro as a number from 0 to 1000000 with at most two decimals.\n");
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":10,\"door\":{}}",
                         "door: give euro as a number from 0 to 1000000 with at most two decimals.\n");
}

static void t_parts_must_agree_with_expected(ctest_t *t) {
    CHECK(t, mtfx_open(call_time()));
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":100,\"low\":100.01}",
                         "low: must not be above expected.\n");
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":100,\"high\":99.99}",
                         "high: must not be below expected.\n");
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":100,\"bar\":60,\"door\":40.01}",
                         "bar, door: together must not be above expected.\n");
    check_refused_amount(t, "{\"date\":\"2026-12-12\",\"expected\":100,\"door\":100.01}",
                         "bar, door: together must not be above expected.\n");
    check_expected(t, "{\"date\":\"2026-12-12\",\"expected\":100,\"low\":100,\"high\":100,\"bar\":60,\"door\":40}",
                   "(Saturday): 100.00 EUR (low 100.00, high 100.00; bar 60.00, door 40.00), made");
}

CTEST_SUITE("moneytool_set", {"first_forecast_of_a_night_is_set", t_first_forecast_of_a_night_is_set},
            {"an_imported_forecast_is_replaced_and_shown_once", t_an_imported_forecast_is_replaced_and_shown_once},
            {"a_hand_forecast_is_replaced_by_a_later_one", t_a_hand_forecast_is_replaced_by_a_later_one},
            {"the_same_forecast_at_the_same_time_is_unchanged", t_the_same_forecast_at_the_same_time_is_unchanged},
            {"the_same_figures_called_later_are_unchanged_and_keep_their_time",
             t_the_same_figures_called_later_are_unchanged_and_keep_their_time},
            {"one_figure_different_called_later_is_set", t_one_figure_different_called_later_is_set},
            {"the_same_figures_by_hand_replace_an_import", t_the_same_figures_by_hand_replace_an_import},
            {"a_stored_forecast_made_later_refuses_the_call", t_a_stored_forecast_made_later_refuses_the_call},
            {"a_full_table_refuses_a_new_night_and_still_replaces",
             t_a_full_table_refuses_a_new_night_and_still_replaces},
            {"a_rejection_for_another_reason_names_its_code", t_a_rejection_for_another_reason_names_its_code},
            {"a_failed_submit_is_not_set_and_changes_nothing", t_a_failed_submit_is_not_set_and_changes_nothing},
            {"euro_amounts_parse_exactly_from_the_number_text", t_euro_amounts_parse_exactly_from_the_number_text},
            {"bad_euro_amounts_are_argument_errors", t_bad_euro_amounts_are_argument_errors},
            {"parts_must_agree_with_expected", t_parts_must_agree_with_expected})
