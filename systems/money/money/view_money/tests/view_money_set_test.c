#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/tests/view_money_bench.h"

enum { ALL_PARTS = FORECAST_PART_LOW | FORECAST_PART_BAR | FORECAST_PART_DOOR };

static const char example_forecast[] =
    "Forecast for night 2026-12-12 (Saturday): 1450.00 EUR (low 1200.00; bar 1100.00, door 350.00), made 2026-12-02 "
    "16:03 by hand, gross (VAT included).\n";

static char expected_text[512];

static const char *with_head(const char *head, const char *forecast) {
    strcpy(expected_text, head);
    strcat(expected_text, forecast);
    return expected_text;
}

static bool stage_example(int64_t made_utc, int64_t door_cents) {
    const int64_t parts[4] = {120000, 0, 110000, door_cents};
    return vmb_forecast("2026-12-12", MONEY_FORECAST_HAND, made_utc, 145000) &&
           vmb_forecast_parts("2026-12-12", ALL_PARTS, parts);
}

static money_answered_money replaced_import(void) {
    money_answered_money answered = vmb_set(MONEY_OUTCOME_CHANGED, "2026-12-12");
    answered.replaced = 1;
    answered.replaced_made_utc = vmb_local("2026-12-01", 11, 30);
    answered.replaced_expected_cents = 130000;
    answered.replaced_source = MONEY_FORECAST_IMPORT;
    return answered;
}

static void t_first_forecast_of_a_night_is_set(ctest_t *test) {
    money_answered_money answered = vmb_set(MONEY_OUTCOME_CHANGED, "2026-12-12");
    bool is_error = true;
    CHECK(test, vmb_reset() && stage_example(vmb_local("2026-12-02", 16, 3), 35000));
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error), with_head("Set.\n", example_forecast));
    CHECK(test, !is_error);
}

static void t_an_imported_forecast_is_replaced_and_shown_once(ctest_t *test) {
    money_answered_money answered = replaced_import();
    bool is_error = true;
    CHECK(test, vmb_reset() && stage_example(vmb_local("2026-12-02", 16, 3), 35000));
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error),
                 with_head("Set; it replaces the forecast made 2026-12-01 11:30 by import (expected 1300.00 EUR).\n",
                           example_forecast));
    CHECK(test, !is_error);
    CHECK(test, strstr(vmb_text(), "1300.00 EUR,") == NULL);
}

static void t_a_hand_forecast_is_replaced_by_a_later_one(ctest_t *test) {
    money_answered_money answered = vmb_set(MONEY_OUTCOME_CHANGED, "2026-12-12");
    bool is_error = true;
    answered.replaced = 1;
    answered.replaced_made_utc = vmb_local("2026-12-02", 16, 3);
    answered.replaced_expected_cents = 145000;
    answered.replaced_source = MONEY_FORECAST_HAND;
    CHECK(test, vmb_reset() && vmb_forecast("2026-12-12", MONEY_FORECAST_HAND, vmb_local("2026-12-02", 17, 3), 150050));
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error),
                 "Set; it replaces the forecast made 2026-12-02 16:03 by hand (expected 1450.00 EUR).\n"
                 "Forecast for night 2026-12-12 (Saturday): 1500.50 EUR, made 2026-12-02 17:03 by hand, gross (VAT "
                 "included).\n");
    CHECK(test, !is_error);
}

static void t_the_same_forecast_at_the_same_time_is_unchanged(ctest_t *test) {
    money_answered_money answered = vmb_set(MONEY_OUTCOME_UNCHANGED, "2026-12-12");
    bool is_error = true;
    CHECK(test, vmb_reset() && stage_example(vmb_local("2026-12-02", 16, 3), 35000));
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error), with_head("Unchanged.\n", example_forecast));
    CHECK(test, !is_error);
}

static void t_the_same_figures_called_later_are_unchanged_and_keep_their_time(ctest_t *test) {
    money_answered_money answered = vmb_set(MONEY_OUTCOME_UNCHANGED, "2026-12-12");
    bool is_error = true;
    CHECK(test, vmb_reset() && stage_example(vmb_local("2026-12-02", 16, 3), 35000));
    vmb_set_now(vmb_local("2026-12-02", 17, 3));
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error), with_head("Unchanged.\n", example_forecast));
    CHECK(test, !is_error);
}

static void t_one_figure_different_called_later_is_set(ctest_t *test) {
    money_answered_money answered = vmb_set(MONEY_OUTCOME_CHANGED, "2026-12-12");
    bool is_error = true;
    answered.replaced = 1;
    answered.replaced_made_utc = vmb_local("2026-12-02", 16, 3);
    answered.replaced_expected_cents = 145000;
    answered.replaced_source = MONEY_FORECAST_HAND;
    CHECK(test, vmb_reset() && stage_example(vmb_local("2026-12-02", 17, 3), 34999));
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error),
                 "Set; it replaces the forecast made 2026-12-02 16:03 by hand (expected 1450.00 EUR).\n"
                 "Forecast for night 2026-12-12 (Saturday): 1450.00 EUR (low 1200.00; bar 1100.00, door 349.99), "
                 "made 2026-12-02 17:03 by hand, gross (VAT included).\n");
    CHECK(test, !is_error);
}

static void t_the_same_figures_by_hand_replace_an_import(ctest_t *test) {
    money_answered_money answered = replaced_import();
    bool is_error = true;
    CHECK(test, vmb_reset() && vmb_forecast("2026-12-12", MONEY_FORECAST_HAND, vmb_local("2026-12-02", 16, 3), 130000));
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error),
                 "Set; it replaces the forecast made 2026-12-01 11:30 by import (expected 1300.00 EUR).\n"
                 "Forecast for night 2026-12-12 (Saturday): 1300.00 EUR, made 2026-12-02 16:03 by hand, gross (VAT "
                 "included).\n");
    CHECK(test, !is_error);
}

static void t_a_stored_forecast_made_later_refuses_the_call(ctest_t *test) {
    money_answered_money answered = vmb_set(MONEY_OUTCOME_REFUSED, "2026-12-12");
    bool is_error = false;
    answered.reason = MONEY_FORECAST_REJECT_OLDER;
    CHECK(test, vmb_reset() && vmb_forecast("2026-12-12", MONEY_FORECAST_IMPORT, vmb_local("2026-12-01", 11, 30), 130000));
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error),
                 "Refused: the stored forecast of 2026-12-12 was made later (2026-12-01 11:30) than this call; nothing "
                 "changed.\n"
                 "Forecast for night 2026-12-12 (Saturday): 1300.00 EUR, made 2026-12-01 11:30 by import, gross (VAT "
                 "included).\n");
    CHECK(test, is_error);
}

static void t_a_full_table_refuses_a_new_night_and_still_replaces(ctest_t *test) {
    money_answered_money refused = vmb_set(MONEY_OUTCOME_REFUSED, "2029-12-12");
    money_answered_money changed = replaced_import();
    int32_t first = vmb_night("2023-01-01");
    char date[11];
    bool is_error = false;
    bool filled = vmb_reset();
    refused.reason = MONEY_FORECAST_REJECT_FULL;
    for (int32_t index = 0; index < FORECAST_CAP && filled; index++) {
        date[eutime_day_to_text(first + index, date, 10)] = 0;
        filled = vmb_forecast(date, MONEY_FORECAST_IMPORT, 1000, 100);
    }
    CHECK(test, filled);
    CHECK_EQ_STR(test, vmb_run(&refused, &is_error),
                 "Refused: the forecast table is full (1024 nights); nothing changed.\n"
                 "Forecast for night 2029-12-12 (Wednesday): none.\n");
    CHECK(test, is_error);
    changed.night = first;
    changed.replaced_made_utc = 1000;
    changed.replaced_expected_cents = 100;
    CHECK(test, vmb_forecast("2023-01-01", MONEY_FORECAST_HAND, vmb_local("2026-12-02", 16, 3), 1000));
    CHECK_EQ_STR(test, vmb_run(&changed, &is_error),
                 "Set; it replaces the forecast made 1970-01-01 02:16 by import (expected 1.00 EUR).\n"
                 "Forecast for night 2023-01-01 (Sunday): 10.00 EUR, made 2026-12-02 16:03 by hand, gross (VAT "
                 "included).\n");
    CHECK(test, !is_error);
}

static void t_a_rejection_for_another_reason_names_its_code(ctest_t *test) {
    money_answered_money answered = vmb_set(MONEY_OUTCOME_REFUSED, "2026-12-12");
    bool is_error = false;
    answered.reason = 1;
    CHECK(test, vmb_reset());
    CHECK_EQ_STR(test, vmb_run(&answered, &is_error),
                 "Refused: the forecast is not valid (reason 1); nothing changed.\n"
                 "Forecast for night 2026-12-12 (Saturday): none.\n");
    CHECK(test, is_error);
    answered.reason = FORECAST_REJECT_BAD_NIGHT;
    CHECK(test, strstr(vmb_run(&answered, &is_error), "(reason 2)") != NULL && is_error);
    answered.reason = FORECAST_REJECT_BAD_AMOUNT;
    CHECK(test, strstr(vmb_run(&answered, &is_error), "(reason 3)") != NULL && is_error);
    answered.reason = 0;
    CHECK(test, strstr(vmb_run(&answered, &is_error), "(reason 0)") != NULL && is_error);
}

static void t_a_forecast_written_by_a_put_shows_every_part_in_its_place(ctest_t *test) {
    const int64_t parts[4] = {100, 300, 150, 90};
    money_answered_money answered = vmb_set(MONEY_OUTCOME_UNCHANGED, "2026-12-12");
    bool is_error = true;
    CHECK(test, vmb_reset() && vmb_forecast("2026-12-12", MONEY_FORECAST_HAND, vmb_local("2026-12-02", 9, 0), 200));
    CHECK(test, vmb_forecast_parts("2026-12-12", FORECAST_PART_HIGH | FORECAST_PART_DOOR, parts));
    CHECK(test, strstr(vmb_run(&answered, &is_error), "2.00 EUR (high 3.00; door 0.90), made") != NULL);
    CHECK(test, vmb_forecast_parts("2026-12-12", FORECAST_PART_LOW | FORECAST_PART_BAR, parts));
    CHECK(test, strstr(vmb_run(&answered, &is_error), "2.00 EUR (low 1.00; bar 1.50), made") != NULL);
    CHECK(test, vmb_forecast_parts("2026-12-12", FORECAST_PART_LOW | FORECAST_PART_HIGH, parts));
    CHECK(test, strstr(vmb_run(&answered, &is_error), "2.00 EUR (low 1.00, high 3.00), made") != NULL);
}

CTEST_SUITE("view_money_set", {"first_forecast_of_a_night_is_set", t_first_forecast_of_a_night_is_set},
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
            {"a_forecast_written_by_a_put_shows_every_part_in_its_place",
             t_a_forecast_written_by_a_put_shows_every_part_in_its_place})
