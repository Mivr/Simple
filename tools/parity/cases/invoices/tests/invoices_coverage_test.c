#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/invoices/invtool_names.h"
#include "tools/parity/cases/invoices/ivcase_coverage.h"

static ivcase_coverage coverage;

static core_str_t names(void) {
    return (core_str_t){(const char *)ivcase_invtool_names, ivcase_invtool_names_len};
}

static size_t settled_by(unsigned char kind) {
    size_t count = 0;
    for (size_t index = 0; index < coverage.names; index++) {
        count += coverage.settled[index] == kind ? 1u : 0u;
    }
    return count;
}

static void t_every_old_invtool_case_is_settled(ctest_t *test) {
    CHECK(test, ivcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, coverage.names, 61);
    CHECK_EQ_U64(test, coverage.unknown_names, 0);
    for (size_t index = 0; index < coverage.names; index++) {
        core_str_t name = ivcase_coverage_name(names(), index);
        if (coverage.settled[index] == IVCASE_BY_NOTHING || coverage.settled[index] != coverage.claimed[index]) {
            fprintf(stderr, "not settled as claimed: %.*s\n", (int)name.len, name.ptr);
        }
        CHECK(test, coverage.settled[index] != IVCASE_BY_NOTHING);
    }
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
}

static void t_the_three_kinds_of_settling_are_counted(ctest_t *test) {
    CHECK(test, ivcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, settled_by(IVCASE_BY_MODULE), 0);
    CHECK_EQ_U64(test, settled_by(IVCASE_BY_CASE), 49);
    CHECK_EQ_U64(test, settled_by(IVCASE_BY_NOTE), 12);
}

static void t_every_expected_string_occurs_in_the_golden_replies_of_its_block(ctest_t *test) {
    CHECK(test, ivcase_coverage_scan(&coverage, names()));
    CHECK(test, coverage.expectations > 100);
    CHECK_EQ_U64(test, coverage.missed_expectations, 0);
}

static void t_wildcards_match_digits_and_runs_without_a_backslash(ctest_t *test) {
    core_str_t reply = core_str_from_cstr("1 0 Note 4f61-9: raised.\\ninvoice 17 | 2025-10-09 11:53 | Kim | open | waiting\\n");
    CHECK(test, ivcase_coverage_has(reply, core_str_from_cstr("invoice # | ~ | Kim | open | waiting\\n")));
    CHECK(test, ivcase_coverage_has(reply, core_str_from_cstr("Note ~: raised.")));
    CHECK(test, ivcase_coverage_has(reply, core_str_from_cstr("~ | ~ | ~ | open | waiting")));
    CHECK(test, !ivcase_coverage_has(reply, core_str_from_cstr("invoice # | ~ | Sam | open | waiting")));
    CHECK(test, !ivcase_coverage_has(reply, core_str_from_cstr("Note ~; raised")));
    CHECK(test, !ivcase_coverage_has(reply, core_str_from_cstr("raised.~invoice")));
    CHECK(test, !ivcase_coverage_has(reply, core_str_from_cstr("invoice #x")));
    CHECK(test, !ivcase_coverage_has(reply, core_str_from_cstr("Kim | ~ | closed")));
}

static void t_an_unknown_name_and_a_missed_claim_are_counted(ctest_t *test) {
    CHECK(test, ivcase_coverage_scan(&coverage, core_str_from_cstr("invtool_args/each_amount_rule_is_checked module\n")));
    CHECK_EQ_U64(test, coverage.names, 1);
    CHECK(test, coverage.unknown_names > 0);
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
    CHECK(test, ivcase_coverage_scan(&coverage, core_str_from_cstr("invtool_args/each_amount_rule_is_checked unreachable\n")));
    CHECK_EQ_U64(test, coverage.wrong_claims, 1);
}

CTEST_SUITE("invoices_coverage",
            {"every_old_invtool_case_is_settled", t_every_old_invtool_case_is_settled},
            {"the_three_kinds_of_settling_are_counted", t_the_three_kinds_of_settling_are_counted},
            {"every_expected_string_occurs_in_the_golden_replies_of_its_block", t_every_expected_string_occurs_in_the_golden_replies_of_its_block},
            {"wildcards_match_digits_and_runs_without_a_backslash", t_wildcards_match_digits_and_runs_without_a_backslash},
            {"an_unknown_name_and_a_missed_claim_are_counted", t_an_unknown_name_and_a_missed_claim_are_counted})
