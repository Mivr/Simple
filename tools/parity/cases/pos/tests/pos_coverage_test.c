#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/pos/oldtool_names.h"
#include "tools/parity/cases/pos/pscase_coverage.h"

static pscase_coverage coverage;

static core_str_t names(void) {
    return (core_str_t){(const char *)pscase_postool_names, pscase_postool_names_len};
}

static size_t settled_by(unsigned char kind) {
    size_t count = 0;
    for (size_t index = 0; index < coverage.names; index++) {
        count += coverage.settled[index] == kind ? 1u : 0u;
    }
    return count;
}

static void t_every_old_postool_case_is_settled(ctest_t *test) {
    CHECK(test, pscase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, coverage.names, 124);
    CHECK_EQ_U64(test, coverage.unknown_names, 0);
    for (size_t index = 0; index < coverage.names; index++) {
        core_str_t name = pscase_coverage_name(names(), index);
        if (coverage.settled[index] == PSCASE_BY_NOTHING || coverage.settled[index] != coverage.claimed[index]) {
            fprintf(stderr, "not settled as claimed: %.*s\n", (int)name.len, name.ptr);
        }
        CHECK(test, coverage.settled[index] != PSCASE_BY_NOTHING);
    }
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
}

static void t_the_three_kinds_of_settling_are_counted(ctest_t *test) {
    CHECK(test, pscase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, settled_by(PSCASE_BY_MODULE), 100);
    CHECK_EQ_U64(test, settled_by(PSCASE_BY_CASE), 14);
    CHECK_EQ_U64(test, settled_by(PSCASE_BY_NOTE), 10);
}

static void t_every_expected_string_occurs_in_the_golden_replies_of_its_block(ctest_t *test) {
    CHECK(test, pscase_coverage_scan(&coverage, names()));
    CHECK(test, coverage.expectations > 30);
    CHECK_EQ_U64(test, coverage.missed_expectations, 0);
}

static void t_wildcards_match_digits_and_runs_without_a_backslash(ctest_t *test) {
    core_str_t reply = core_str_from_cstr("1 0 Note 4f61-9: raised.\\nproduct 17 | 2025-10-09 11:53 | Kim | open | waiting\\n");
    CHECK(test, pscase_coverage_has(reply, core_str_from_cstr("product # | ~ | Kim | open | waiting\\n")));
    CHECK(test, pscase_coverage_has(reply, core_str_from_cstr("Note ~: raised.")));
    CHECK(test, pscase_coverage_has(reply, core_str_from_cstr("~ | ~ | ~ | open | waiting")));
    CHECK(test, !pscase_coverage_has(reply, core_str_from_cstr("product # | ~ | Sam | open | waiting")));
    CHECK(test, !pscase_coverage_has(reply, core_str_from_cstr("Note ~; raised")));
    CHECK(test, !pscase_coverage_has(reply, core_str_from_cstr("raised.~product")));
    CHECK(test, !pscase_coverage_has(reply, core_str_from_cstr("product #x")));
    CHECK(test, !pscase_coverage_has(reply, core_str_from_cstr("Kim | ~ | closed")));
}

static void t_an_unknown_name_and_a_missed_claim_are_counted(ctest_t *test) {
    CHECK(test, pscase_coverage_scan(&coverage, core_str_from_cstr("postool_table/the_toolset_holds_ten_tools_in_contract_order module\n")));
    CHECK_EQ_U64(test, coverage.names, 1);
    CHECK(test, coverage.unknown_names > 0);
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
    CHECK(test, pscase_coverage_scan(&coverage, core_str_from_cstr("postool_table/the_toolset_holds_ten_tools_in_contract_order unreachable\n")));
    CHECK_EQ_U64(test, coverage.wrong_claims, 1);
}

CTEST_SUITE("pos_coverage",
            {"every_old_postool_case_is_settled", t_every_old_postool_case_is_settled},
            {"the_three_kinds_of_settling_are_counted", t_the_three_kinds_of_settling_are_counted},
            {"every_expected_string_occurs_in_the_golden_replies_of_its_block", t_every_expected_string_occurs_in_the_golden_replies_of_its_block},
            {"wildcards_match_digits_and_runs_without_a_backslash", t_wildcards_match_digits_and_runs_without_a_backslash},
            {"an_unknown_name_and_a_missed_claim_are_counted", t_an_unknown_name_and_a_missed_claim_are_counted})
