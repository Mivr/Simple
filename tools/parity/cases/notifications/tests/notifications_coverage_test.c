#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/notifications/alerttool_names.h"
#include "tools/parity/cases/notifications/ntcase_coverage.h"

static ntcase_coverage coverage;

static core_str_t names(void) {
    return (core_str_t){(const char *)ntcase_alerttool_names, ntcase_alerttool_names_len};
}

static size_t settled_by(unsigned char kind) {
    size_t count = 0;
    for (size_t index = 0; index < coverage.names; index++) {
        count += coverage.settled[index] == kind ? 1u : 0u;
    }
    return count;
}

static void t_every_old_alerttool_case_is_settled(ctest_t *test) {
    CHECK(test, ntcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, coverage.names, 63);
    CHECK_EQ_U64(test, coverage.unknown_names, 0);
    for (size_t index = 0; index < coverage.names; index++) {
        core_str_t name = ntcase_coverage_name(names(), index);
        if (coverage.settled[index] == NTCASE_BY_NOTHING || coverage.settled[index] != coverage.claimed[index]) {
            fprintf(stderr, "not settled as claimed: %.*s\n", (int)name.len, name.ptr);
        }
        CHECK(test, coverage.settled[index] != NTCASE_BY_NOTHING);
    }
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
}

static void t_the_three_kinds_of_settling_are_counted(ctest_t *test) {
    CHECK(test, ntcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, settled_by(NTCASE_BY_MODULE), 14);
    CHECK_EQ_U64(test, settled_by(NTCASE_BY_CASE), 44);
    CHECK_EQ_U64(test, settled_by(NTCASE_BY_NOTE), 5);
}

static void t_every_expected_string_occurs_in_the_golden_replies_of_its_block(ctest_t *test) {
    CHECK(test, ntcase_coverage_scan(&coverage, names()));
    CHECK(test, coverage.expectations > 80);
    CHECK_EQ_U64(test, coverage.missed_expectations, 0);
}

static void t_wildcards_match_digits_and_runs_without_a_backslash(ctest_t *test) {
    core_str_t reply = core_str_from_cstr("1 0 Note 4f61-9: raised.\\nnotification 17 | 2025-10-09 11:53 | Kim | open | waiting\\n");
    CHECK(test, ntcase_coverage_has(reply, core_str_from_cstr("notification # | ~ | Kim | open | waiting\\n")));
    CHECK(test, ntcase_coverage_has(reply, core_str_from_cstr("Note ~: raised.")));
    CHECK(test, ntcase_coverage_has(reply, core_str_from_cstr("~ | ~ | ~ | open | waiting")));
    CHECK(test, !ntcase_coverage_has(reply, core_str_from_cstr("notification # | ~ | Sam | open | waiting")));
    CHECK(test, !ntcase_coverage_has(reply, core_str_from_cstr("Note ~; raised")));
    CHECK(test, !ntcase_coverage_has(reply, core_str_from_cstr("raised.~notification")));
    CHECK(test, !ntcase_coverage_has(reply, core_str_from_cstr("notification #x")));
    CHECK(test, !ntcase_coverage_has(reply, core_str_from_cstr("Kim | ~ | closed")));
}

static void t_an_unknown_name_and_a_missed_claim_are_counted(ctest_t *test) {
    CHECK(test, ntcase_coverage_scan(&coverage, core_str_from_cstr("alerttool_args/list_refuses_what_is_not_an_object module\n")));
    CHECK_EQ_U64(test, coverage.names, 1);
    CHECK(test, coverage.unknown_names > 0);
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
    CHECK(test, ntcase_coverage_scan(&coverage, core_str_from_cstr("alerttool_args/list_refuses_what_is_not_an_object unreachable\n")));
    CHECK_EQ_U64(test, coverage.wrong_claims, 1);
}

CTEST_SUITE("notifications_coverage",
            {"every_old_alerttool_case_is_settled", t_every_old_alerttool_case_is_settled},
            {"the_three_kinds_of_settling_are_counted", t_the_three_kinds_of_settling_are_counted},
            {"every_expected_string_occurs_in_the_golden_replies_of_its_block", t_every_expected_string_occurs_in_the_golden_replies_of_its_block},
            {"wildcards_match_digits_and_runs_without_a_backslash", t_wildcards_match_digits_and_runs_without_a_backslash},
            {"an_unknown_name_and_a_missed_claim_are_counted", t_an_unknown_name_and_a_missed_claim_are_counted})
