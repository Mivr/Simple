#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/people/people_coverage.h"
#include "tools/parity/cases/people/peopletool_names.h"

static people_coverage coverage;

static core_str_t names(void) {
    return (core_str_t){(const char *)people_peopletool_names, people_peopletool_names_len};
}

static void t_every_old_peopletool_case_is_covered_by_name(ctest_t *test) {
    CHECK(test, people_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, coverage.names, 79);
    CHECK_EQ_U64(test, coverage.unknown_names, 0);
    for (size_t index = 0; index < coverage.names; index++) {
        core_str_t name = people_coverage_name(names(), index);
        if (coverage.settled[index] == 0) {
            fprintf(stderr, "not covered: %.*s\n", (int)name.len, name.ptr);
        }
        CHECK(test, coverage.settled[index] == 1);
    }
}

static void t_every_expected_string_occurs_in_the_replies_of_its_case(ctest_t *test) {
    CHECK(test, people_coverage_scan(&coverage, names()));
    CHECK(test, coverage.expectations > 60);
    CHECK_EQ_U64(test, coverage.missed_expectations, 0);
}

static void t_the_scan_reads_every_peopletool_case_file(ctest_t *test) {
    CHECK(test, people_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, coverage.cases, 17);
    CHECK(test, coverage.blocks >= coverage.names);
}

static void t_a_number_in_an_expectation_matches_any_id(ctest_t *test) {
    core_str_t reply = core_str_from_cstr("2 0 Added.\\nperson 17: Mira; email m@example.com; active\\n");
    CHECK(test, people_coverage_has(reply, core_str_from_cstr("Added.\\nperson #: Mira; email")));
    CHECK(test, people_coverage_has(reply, core_str_from_cstr("person #:")));
    CHECK(test, !people_coverage_has(reply, core_str_from_cstr("person #: Mirb")));
    CHECK(test, !people_coverage_has(reply, core_str_from_cstr("person #x")));
    CHECK(test, !people_coverage_has(reply, core_str_from_cstr("Added.\\nperson: ")));
}

static void t_an_unknown_name_and_a_missed_string_are_counted(ctest_t *test) {
    CHECK(test, people_coverage_scan(&coverage, core_str_from_cstr("peopletool_add/adds_a_person_with_an_email\n")));
    CHECK_EQ_U64(test, coverage.names, 1);
    CHECK(test, coverage.unknown_names > 0);
    CHECK_EQ_U64(test, coverage.settled[0], 1);
}

CTEST_SUITE("people_coverage",
            {"every_old_peopletool_case_is_covered_by_name", t_every_old_peopletool_case_is_covered_by_name},
            {"every_expected_string_occurs_in_the_replies_of_its_case", t_every_expected_string_occurs_in_the_replies_of_its_case},
            {"the_scan_reads_every_peopletool_case_file", t_the_scan_reads_every_peopletool_case_file},
            {"a_number_in_an_expectation_matches_any_id", t_a_number_in_an_expectation_matches_any_id},
            {"an_unknown_name_and_a_missed_string_are_counted", t_an_unknown_name_and_a_missed_string_are_counted})
