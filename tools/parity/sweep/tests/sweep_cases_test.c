#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/sweep/tests/sweepkit.h"

static void t_writes_the_missing_required_cases(ctest_t *test) {
    const char *text = sweepkit_case("cash.void");
    CHECK(test, text != NULL);
    CHECK(test, core_str_starts_with(core_str_from_cstr(text), core_str_from_cstr("case sweep-cash-void\nat 1760000000\n")));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"reason\":\"a\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":1}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":1,\"reason\":\"a\"}"));
}

static void t_the_other_arguments_stay_valid_when_one_is_missing(ctest_t *test) {
    const char *text = sweepkit_case("labour.set_role");
    CHECK(test, text != NULL);
    CHECK(test, sweepkit_has_line(text, "call token:caller01 labour.set_role {\"role\":\"bar\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 labour.set_role {\"position\":\"a\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 labour.set_role {\"position\":\"a\",\"role\":\"bar\",\"zz_unknown\":1}"));
}

static void t_writes_every_wrong_type(ctest_t *test) {
    const char *text = sweepkit_case("cash.void");
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":\"x\",\"reason\":\"a\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":1.5,\"reason\":\"a\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":null,\"reason\":\"a\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":[],\"reason\":\"a\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":1,\"reason\":7}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":1,\"reason\":\"a\",\"before_count\":\"x\"}"));
    CHECK(test, !sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":7,\"reason\":\"a\"}"));
    CHECK(test, !sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":1,\"reason\":\"x\"}"));
}

static void t_a_number_accepts_an_integer_and_a_fraction(ctest_t *test) {
    const char *text = sweepkit_case("money.set_forecast");
    CHECK(test, text != NULL);
    CHECK(test, !sweepkit_has_line(text, "call token:caller01 money.set_forecast {\"date\":\"2026-01-05\",\"expected\":7}"));
    CHECK(test, !sweepkit_has_line(text, "call token:caller01 money.set_forecast {\"date\":\"2026-01-05\",\"expected\":1.5}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 money.set_forecast {\"date\":\"2026-01-05\",\"expected\":true}"));
}

static void t_writes_bounds(ctest_t *test) {
    const char *text = sweepkit_case("cash.void");
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":0,\"reason\":\"a\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":6144,\"reason\":\"a\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 cash.void {\"entry_id\":6145,\"reason\":\"a\"}"));
    text = sweepkit_case("money.set_forecast");
    CHECK(test, sweepkit_has_line(text, "call token:caller01 money.set_forecast {\"date\":\"2026-01-05\",\"expected\":-1}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 money.set_forecast {\"date\":\"2026-01-05\",\"expected\":1000001}"));
}

static void t_text_bounds_are_lengths_and_enum_values(ctest_t *test) {
    const char *text = sweepkit_case("labour.set_role");
    CHECK(test, sweepkit_has_line(text, "call token:caller01 labour.set_role {\"position\":\"\",\"role\":\"bar\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 labour.set_role {\"position\":\"aaaaaaaaaaaaaaaaaaaaaaaa\",\"role\":\"bar\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 labour.set_role {\"position\":\"aaaaaaaaaaaaaaaaaaaaaaaaa\",\"role\":\"bar\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 labour.set_role {\"position\":\"a\",\"role\":\"zz_not_listed\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 labour.set_role {\"position\":\"   \",\"role\":\"bar\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 labour.set_role {\"position\":\"\\q\",\"role\":\"bar\"}"));
}

static void t_a_fractional_limit_moves_by_its_last_digit(ctest_t *test) {
    const char *text = sweepkit_case("bank.request_payment");
    CHECK(test, text != NULL);
    CHECK(test, sweepkit_has_line(text, "call token:caller01 bank.request_payment {\"amount\":0.00,\"reason\":\"a\",\"due_date\":\"2026-01-05\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 bank.request_payment {\"amount\":0.01,\"reason\":\"a\",\"due_date\":\"2026-01-05\"}"));
    CHECK(test, sweepkit_has_line(text, "call token:caller01 bank.request_payment {\"amount\":100001,\"reason\":\"a\",\"due_date\":\"2026-01-05\"}"));
}

static void t_array_bounds_count_items(ctest_t *test) {
    const char *text = sweepkit_case("books.submit_lines");
    CHECK(test, text != NULL);
    CHECK(test, sweepkit_has_line(text, "call token:caller01 books.submit_lines {\"statement_id\":1,\"lines\":[]}"));
    CHECK(test, sweepkit_lines(text, "call token:caller01 books.submit_lines {\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-01-05\"") >= 3);
}

CTEST_SUITE("sweep_cases", {"writes_the_missing_required_cases", t_writes_the_missing_required_cases},
            {"the_other_arguments_stay_valid_when_one_is_missing", t_the_other_arguments_stay_valid_when_one_is_missing},
            {"writes_every_wrong_type", t_writes_every_wrong_type},
            {"a_number_accepts_an_integer_and_a_fraction", t_a_number_accepts_an_integer_and_a_fraction},
            {"writes_bounds", t_writes_bounds}, {"text_bounds_are_lengths_and_enum_values", t_text_bounds_are_lengths_and_enum_values},
            {"a_fractional_limit_moves_by_its_last_digit", t_a_fractional_limit_moves_by_its_last_digit},
            {"array_bounds_count_items", t_array_bounds_count_items})
