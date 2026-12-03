#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/reservations/resvtool_names.h"
#include "tools/parity/cases/reservations/rvcase_coverage.h"

static rvcase_coverage coverage;

static core_str_t names(void) {
    return (core_str_t){(const char *)rvcase_resvtool_names, rvcase_resvtool_names_len};
}

static size_t settled_by(unsigned char kind) {
    size_t count = 0;
    for (size_t index = 0; index < coverage.names; index++) {
        count += coverage.settled[index] == kind ? 1u : 0u;
    }
    return count;
}

static void t_every_old_resvtool_case_is_settled(ctest_t *test) {
    CHECK(test, rvcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, coverage.names, 60);
    CHECK_EQ_U64(test, coverage.unknown_names, 0);
    for (size_t index = 0; index < coverage.names; index++) {
        core_str_t name = rvcase_coverage_name(names(), index);
        if (coverage.settled[index] == RVCASE_BY_NOTHING || coverage.settled[index] != coverage.claimed[index]) {
            fprintf(stderr, "not settled as claimed: %.*s\n", (int)name.len, name.ptr);
        }
        CHECK(test, coverage.settled[index] != RVCASE_BY_NOTHING);
    }
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
}

static void t_the_three_kinds_of_settling_are_counted(ctest_t *test) {
    CHECK(test, rvcase_coverage_scan(&coverage, names()));
    CHECK_EQ_U64(test, settled_by(RVCASE_BY_MODULE), 45);
    CHECK_EQ_U64(test, settled_by(RVCASE_BY_CASE), 8);
    CHECK_EQ_U64(test, settled_by(RVCASE_BY_NOTE), 7);
}

static void t_every_expected_string_occurs_in_the_golden_replies_of_its_block(ctest_t *test) {
    CHECK(test, rvcase_coverage_scan(&coverage, names()));
    CHECK(test, coverage.expectations > 40);
    CHECK_EQ_U64(test, coverage.missed_expectations, 0);
}

static void t_wildcards_match_digits_and_runs_without_a_backslash(ctest_t *test) {
    core_str_t reply = core_str_from_cstr("1 0 Reservation 4f61-9: change waiting.\\nchange 17 | 2025-10-09 11:53 | Mira | book | waiting\\n");
    CHECK(test, rvcase_coverage_has(reply, core_str_from_cstr("change # | ~ | Mira | book | waiting\\n")));
    CHECK(test, rvcase_coverage_has(reply, core_str_from_cstr("Reservation ~: change waiting.")));
    CHECK(test, rvcase_coverage_has(reply, core_str_from_cstr("~ | ~ | ~ | book | waiting")));
    CHECK(test, !rvcase_coverage_has(reply, core_str_from_cstr("change # | ~ | Ivan | book | waiting")));
    CHECK(test, !rvcase_coverage_has(reply, core_str_from_cstr("Reservation ~; change")));
    CHECK(test, !rvcase_coverage_has(reply, core_str_from_cstr("waiting.~change")));
    CHECK(test, !rvcase_coverage_has(reply, core_str_from_cstr("change #x")));
    CHECK(test, !rvcase_coverage_has(reply, core_str_from_cstr("Mira | ~ | applied")));
}

static void t_an_unknown_name_and_a_missed_claim_are_counted(ctest_t *test) {
    CHECK(test, rvcase_coverage_scan(&coverage, core_str_from_cstr("resvtool_book/a_booking_gets_its_id_at_once_and_waits module\n")));
    CHECK_EQ_U64(test, coverage.names, 1);
    CHECK(test, coverage.unknown_names > 0);
    CHECK_EQ_U64(test, coverage.wrong_claims, 0);
    CHECK(test, rvcase_coverage_scan(&coverage, core_str_from_cstr("resvtool_book/a_booking_gets_its_id_at_once_and_waits unreachable\n")));
    CHECK_EQ_U64(test, coverage.wrong_claims, 1);
}

CTEST_SUITE("reservations_coverage",
            {"every_old_resvtool_case_is_settled", t_every_old_resvtool_case_is_settled},
            {"the_three_kinds_of_settling_are_counted", t_the_three_kinds_of_settling_are_counted},
            {"every_expected_string_occurs_in_the_golden_replies_of_its_block", t_every_expected_string_occurs_in_the_golden_replies_of_its_block},
            {"wildcards_match_digits_and_runs_without_a_backslash", t_wildcards_match_digits_and_runs_without_a_backslash},
            {"an_unknown_name_and_a_missed_claim_are_counted", t_an_unknown_name_and_a_missed_claim_are_counted})
