#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/labour/labourtool_names.h"
#include "tools/parity/cases/labour/lbcase_coverage.h"

static lbcase_coverage coverage;

static core_str_t names(void) {
    return (core_str_t){(const char *)lbcase_labourtool_names, lbcase_labourtool_names_len};
}

static size_t settled_by(unsigned char kind) {
    size_t count = 0;
    for (size_t index = 0; index < coverage.names; index++) {
        count += coverage.settled[index] == kind ? 1u : 0u;
    }
    return count;
}

static void t_every_old_labourtool_case_is_settled(ctest_t *test) {
    CHECK(test, lbcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, coverage.names, 60);
    CHECK_EQ_U64(test, coverage.unknown_names, 0);
    for (size_t index = 0; index < coverage.names; index++) {
        core_str_t name = lbcase_coverage_name(names(), index);
        if (coverage.settled[index] == LBCASE_BY_NOTHING || coverage.settled[index] != coverage.claimed[index]) {
            fprintf(stderr, "not settled as claimed: %.*s\n", (int)name.len, name.ptr);
        }
        CHECK(test, coverage.settled[index] != LBCASE_BY_NOTHING);
    }
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
}

static void t_the_three_kinds_of_settling_are_counted(ctest_t *test) {
    CHECK(test, lbcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, settled_by(LBCASE_BY_MODULE), 7);
    CHECK_EQ_U64(test, settled_by(LBCASE_BY_CASE), 38);
    CHECK_EQ_U64(test, settled_by(LBCASE_BY_HELD), 4);
    CHECK_EQ_U64(test, settled_by(LBCASE_BY_NOTE), 11);
}

static void t_every_expected_string_occurs_in_the_golden_replies_of_its_block(ctest_t *test) {
    CHECK(test, lbcase_coverage_scan(&coverage, names()));
    CHECK(test, coverage.expectations > 100);
    CHECK_EQ_U64(test, coverage.missed_expectations, 0);
}

static void t_wildcards_match_digits_and_runs_without_a_backslash(ctest_t *test) {
    core_str_t reply = core_str_from_cstr("1 0 Shift 4f61-9: change waiting.\\nchange 17 | 2025-10-09 11:53 | Kim | book | waiting\\n");
    CHECK(test, lbcase_coverage_has(reply, core_str_from_cstr("change # | ~ | Kim | book | waiting\\n")));
    CHECK(test, lbcase_coverage_has(reply, core_str_from_cstr("Shift ~: change waiting.")));
    CHECK(test, lbcase_coverage_has(reply, core_str_from_cstr("~ | ~ | ~ | book | waiting")));
    CHECK(test, !lbcase_coverage_has(reply, core_str_from_cstr("change # | ~ | Sam | book | waiting")));
    CHECK(test, !lbcase_coverage_has(reply, core_str_from_cstr("Shift ~; change")));
    CHECK(test, !lbcase_coverage_has(reply, core_str_from_cstr("waiting.~change")));
    CHECK(test, !lbcase_coverage_has(reply, core_str_from_cstr("change #x")));
    CHECK(test, !lbcase_coverage_has(reply, core_str_from_cstr("Kim | ~ | applied")));
}

static void t_an_unknown_name_and_a_missed_claim_are_counted(ctest_t *test) {
    CHECK(test, lbcase_coverage_scan(&coverage, core_str_from_cstr("labourtool_report/the_report_defaults_to_the_current_month module\n")));
    CHECK_EQ_U64(test, coverage.names, 1);
    CHECK(test, coverage.unknown_names > 0);
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
    CHECK(test, lbcase_coverage_scan(&coverage, core_str_from_cstr("labourtool_report/the_report_defaults_to_the_current_month unreachable\n")));
    CHECK_EQ_U64(test, coverage.wrong_claims, 1);
}

CTEST_SUITE("labour_coverage",
            {"every_old_labourtool_case_is_settled", t_every_old_labourtool_case_is_settled},
            {"the_three_kinds_of_settling_are_counted", t_the_three_kinds_of_settling_are_counted},
            {"every_expected_string_occurs_in_the_golden_replies_of_its_block", t_every_expected_string_occurs_in_the_golden_replies_of_its_block},
            {"wildcards_match_digits_and_runs_without_a_backslash", t_wildcards_match_digits_and_runs_without_a_backslash},
            {"an_unknown_name_and_a_missed_claim_are_counted", t_an_unknown_name_and_a_missed_claim_are_counted})
