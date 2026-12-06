#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/calcase_coverage.h"
#include "tools/parity/cases/calendar/caltool_names.h"

static calcase_coverage coverage;

static core_str_t names(void) {
    return (core_str_t){(const char *)calcase_caltool_names, calcase_caltool_names_len};
}

static void t_every_old_caltool_case_is_covered_by_name(ctest_t *test) {
    CHECK(test, calcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, coverage.names, 110);
    CHECK_EQ_U64(test, coverage.unknown_names, 0);
    for (size_t index = 0; index < coverage.names; index++) {
        core_str_t name = calcase_coverage_name(names(), index);
        if (coverage.settled[index] == 0) {
            fprintf(stderr, "not covered: %.*s\n", (int)name.len, name.ptr);
        }
        CHECK(test, coverage.settled[index] != 0);
    }
}

static void t_every_expected_string_occurs_in_the_replies_of_its_case(ctest_t *test) {
    CHECK(test, calcase_coverage_scan(&coverage, names()));
    CHECK(test, coverage.expectations > 100);
    CHECK_EQ_U64(test, coverage.missed_expectations, 0);
}

static void t_the_scan_reads_every_caltool_case_file(ctest_t *test) {
    CHECK(test, calcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, coverage.cases, 11);
    CHECK(test, coverage.blocks >= 28);
}

static void t_a_number_in_an_expectation_matches_any_id(ctest_t *test) {
    core_str_t reply = core_str_from_cstr("2 0 Added.\\nperson 17: Mira; email m@example.com; active\\n");
    CHECK(test, calcase_coverage_has(reply, core_str_from_cstr("Added.\\nperson #: Mira; email")));
    CHECK(test, calcase_coverage_has(reply, core_str_from_cstr("person #:")));
    CHECK(test, !calcase_coverage_has(reply, core_str_from_cstr("person #: Mirb")));
    CHECK(test, !calcase_coverage_has(reply, core_str_from_cstr("person #x")));
    CHECK(test, !calcase_coverage_has(reply, core_str_from_cstr("Added.\\nperson: ")));
}

static void t_an_unknown_name_and_a_missed_string_are_counted(ctest_t *test) {
    CHECK(test, calcase_coverage_scan(&coverage, core_str_from_cstr("caltool_args/limit_zero_is_rejected module\n")));
    CHECK_EQ_U64(test, coverage.names, 1);
    CHECK(test, coverage.unknown_names > 0);
    CHECK_EQ_U64(test, coverage.settled[0], CALCASE_BY_MODULE);
}

CTEST_SUITE("calcase_coverage",
            {"every_old_caltool_case_is_covered_by_name", t_every_old_caltool_case_is_covered_by_name},
            {"every_expected_string_occurs_in_the_replies_of_its_case", t_every_expected_string_occurs_in_the_replies_of_its_case},
            {"the_scan_reads_every_caltool_case_file", t_the_scan_reads_every_caltool_case_file},
            {"a_number_in_an_expectation_matches_any_id", t_a_number_in_an_expectation_matches_any_id},
            {"an_unknown_name_and_a_missed_string_are_counted", t_an_unknown_name_and_a_missed_string_are_counted})
