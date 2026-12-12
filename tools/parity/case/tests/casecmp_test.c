#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/tests/casekit.h"

static const char transcript[] = "case c1\n1 0 Active people: 2.\n2 1 Refused: no.\n";
static const char changed_transcript[] = "case c1\n1 0 Active people: 2.\n2 1 Refused: nope.\n";
static const char dump[] = "people 1 Ann\npeople 2 Bob\nresv 1 x\n";
static const char changed_dump[] = "people 1 Ann\npeople 2 Bobby\nresv 1 x\n";
static const char step_entry[] = "case c1 step 2\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n";
static const char dump_entry[] = "case c1 dump people\nold people 2 Bob\nnew people 2 Bobby\n";

static casecmp_verdict compare_with(const char *accepted, casekit_sides sides) {
    if (casekit_accept(accepted) != CASE_OK) {
        return CASECMP_E_ARG;
    }
    return casekit_compare("c1", sides);
}

static void t_equal_transcripts_and_dumps_pass(ctest_t *test) {
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){transcript, transcript, dump, dump}), CASECMP_PASS);
    CHECK_EQ_STR(test, casekit_report(), "pass: 0 differing, 5 equal, 0 accepted\n");
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){"case c1\n", "case c1\n", "", ""}), CASECMP_PASS);
    CHECK_EQ_STR(test, casekit_report(), "pass: 0 differing, 0 equal, 0 accepted\n");
    CHECK_EQ_I64(test, compare_with(step_entry, (casekit_sides){transcript, transcript, dump, dump}), CASECMP_PASS);
    CHECK_EQ_U64(test, casekit_counts().accepted, 0);
}

static void t_a_differing_dump_line_fails_the_case(ctest_t *test) {
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){transcript, transcript, dump, changed_dump}), CASECMP_FAIL);
    CHECK_EQ_STR(test, casekit_report(), "dump line 2 (people): differs\nold: people 2 Bob\nnew: people 2 Bobby\n"
                                         "fail: 1 differing, 4 equal, 0 accepted\n");
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){transcript, transcript, dump, "people 1 Ann\npeople 2 Bob\n"}),
                 CASECMP_FAIL);
    CHECK_EQ_STR(test, casekit_report(), "dump line 3 (resv): differs\nold: resv 1 x\nnew none\n"
                                         "fail: 1 differing, 4 equal, 0 accepted\n");
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){transcript, transcript, "", "x\n"}), CASECMP_FAIL);
    CHECK_EQ_STR(test, casekit_report(), "dump line 1: differs\nold none\nnew: x\nfail: 1 differing, 2 equal, 0 accepted\n");
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){transcript, transcript, "a\n", "a"}), CASECMP_FAIL);
    CHECK_EQ_STR(test, casekit_report(), "the new dump does not end with a line feed\nfail: 1 differing, 3 equal, 0 accepted\n");
}

static void t_a_differing_step_fails_the_case(ctest_t *test) {
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){transcript, changed_transcript, dump, dump}), CASECMP_FAIL);
    CHECK_EQ_STR(test, casekit_report(), "step 2: differs\nold: 2 1 Refused: no.\nnew: 2 1 Refused: nope.\n"
                                         "fail: 1 differing, 4 equal, 0 accepted\n");
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){transcript, "case c1\n1 0 Active people: 2.\n", dump, dump}),
                 CASECMP_FAIL);
    CHECK_EQ_STR(test, casekit_report(), "step 2: differs\nold: 2 1 Refused: no.\nnew none\n"
                                         "fail: 1 differing, 4 equal, 0 accepted\n");
}

static void t_a_transcript_of_another_shape_fails(ctest_t *test) {
    static const char *const malformed[] = {"case c1\n1 0 a\n3 0 b\n", "case c1\n1 2 a\n2 0 b\n", "case c1\n1 0a\n2 0 b\n",
                                            "case c1\n01 0 a\n2 0 b\n", "case c1\nx\n2 0 b\n"};
    for (size_t index = 0; index < sizeof malformed / sizeof malformed[0]; index++) {
        CHECK_EQ_I64(test, compare_with("", (casekit_sides){malformed[index], malformed[index], dump, dump}), CASECMP_FAIL);
        CHECK_EQ_U64(test, casekit_counts().differing, 1);
    }
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){"case c2\n", "case c1\n", "", ""}), CASECMP_FAIL);
    CHECK_EQ_STR(test, casekit_report(), "the old transcript is not a transcript of case c1\n"
                                         "fail: 1 differing, 0 equal, 0 accepted\n");
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){"case c1\n", "case c1 \n", "", ""}), CASECMP_FAIL);
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){"", "", "", ""}), CASECMP_FAIL);
    CHECK_EQ_U64(test, casekit_counts().differing, 2);
    CHECK_EQ_I64(test, compare_with("", (casekit_sides){"case c1", "case c1", "", ""}), CASECMP_FAIL);
    CHECK_EQ_U64(test, casekit_counts().differing, 2);
}

static void t_an_accepted_entry_matches_case_step_and_both_lines_exactly(ctest_t *test) {
    CHECK_EQ_I64(test, compare_with(step_entry, (casekit_sides){transcript, changed_transcript, dump, dump}),
                 CASECMP_PASS);
    CHECK_EQ_STR(test, casekit_report(), "step 2: accepted by the entry of accepted line 1\n"
                                         "pass: 0 differing, 4 equal, 1 accepted\n");
    CHECK_EQ_I64(test, compare_with(dump_entry, (casekit_sides){transcript, transcript, dump, changed_dump}),
                 CASECMP_PASS);
    CHECK_EQ_STR(test, casekit_report(), "dump line 2 (people): accepted by the entry of accepted line 1\n"
                                         "pass: 0 differing, 4 equal, 1 accepted\n");
}

static void t_an_entry_that_differs_in_one_part_accepts_nothing(ctest_t *test) {
    static const char *const near[] = {
        "case c2 step 2\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n",
        "case c1 step 2\nold 2 1 Refused: no. \nnew 2 1 Refused: nope.\n",
        "case c1 step 2\nold 2 1 Refused: no.\nnew 2 1 Refused: nope\n",
        "case c1 step 2\nold 2 1 Refused: nope.\nnew 2 1 Refused: no.\n",
        "case c1 dump 2\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n",
        "case c1.x step 2\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n",
    };
    for (size_t index = 0; index < sizeof near / sizeof near[0]; index++) {
        CHECK_EQ_I64(test, compare_with(near[index], (casekit_sides){transcript, changed_transcript, dump, dump}),
                     CASECMP_FAIL);
        CHECK_EQ_U64(test, casekit_counts().accepted, 0);
    }
    CHECK_EQ_I64(test, compare_with("case c1 dump peop\nold people 2 Bob\nnew people 2 Bobby\n",
                                    (casekit_sides){transcript, transcript, dump, changed_dump}),
                 CASECMP_FAIL);
    CHECK_EQ_I64(test, compare_with("case c1 dump people\nold people 2 Bob\nnew peoplx 2 Bob\n",
                                    (casekit_sides){transcript, transcript, dump, "people 1 Ann\npeoplx 2 Bob\nresv 1 x\n"}),
                 CASECMP_FAIL);
}

static void t_an_entry_for_another_step_accepts_nothing(ctest_t *test) {
    CHECK_EQ_I64(test, compare_with("case c1 step 1\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n",
                                    (casekit_sides){transcript, changed_transcript, dump, dump}),
                 CASECMP_FAIL);
    CHECK_EQ_STR(test, casekit_report(), "step 2: differs\nold: 2 1 Refused: no.\nnew: 2 1 Refused: nope.\n"
                                         "fail: 1 differing, 4 equal, 0 accepted\n");
    CHECK_EQ_I64(test, compare_with("case c1 step 3\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n",
                                    (casekit_sides){transcript, changed_transcript, dump, dump}),
                 CASECMP_FAIL);
    CHECK_EQ_I64(test, compare_with("case c1 step 2\nold people 2 Bob\nnew people 2 Bobby\n",
                                    (casekit_sides){transcript, transcript, dump, changed_dump}),
                 CASECMP_FAIL);
    CHECK_EQ_U64(test, casekit_counts().accepted, 0);
}

static void t_an_entry_accepts_one_line_only(ctest_t *test) {
    static const char twice_old[] = "a 1\na 1\n";
    static const char twice_new[] = "a 2\na 2\n";
    static const char entry[] = "case c1 dump a\nold a 1\nnew a 2\n";
    char both[sizeof entry * 2u];
    CHECK_EQ_I64(test, compare_with(entry, (casekit_sides){transcript, transcript, twice_old, twice_new}), CASECMP_FAIL);
    CHECK_EQ_U64(test, casekit_counts().accepted, 1);
    CHECK_EQ_U64(test, casekit_counts().differing, 1);
    memcpy(both, entry, sizeof entry - 1u);
    memcpy(both + sizeof entry - 1u, entry, sizeof entry);
    CHECK_EQ_I64(test, compare_with(both, (casekit_sides){transcript, transcript, twice_old, twice_new}), CASECMP_PASS);
    CHECK_EQ_U64(test, casekit_counts().accepted, 2);
    CHECK_EQ_I64(test, casekit_compare("c1", (casekit_sides){transcript, transcript, twice_old, twice_new}), CASECMP_PASS);
}

static const char reads_swapped[] = "case c1 dump exchange\nold exchange viva api.wallets 200 GET /api/wallets \n"
                                    "new exchange viva api.transactions 200 GET /api/transactions?to=2 \n";
static const char write_swapped[] = "case c1 dump exchange\nold exchange viva api.wallets 200 GET /api/wallets \n"
                                    "new exchange viva search 200 POST /search {} \n";
static const char write_shifted[] = "case c1 dump exchange\nold exchange viva search 200 POST /search {\"to\":1} \n"
                                    "new exchange viva search 200 POST /search {\"to\":2} \n";

static void t_a_reorder_entry_is_accepted_only_between_two_reads(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_accept(reads_swapped), CASE_OK);
    CHECK_EQ_I64(test, casekit_accept(write_swapped), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(),
                 "accepted line 3: an entry that pairs two different exchanges (a reorder) is accepted only between two GET reads");
    CHECK_EQ_I64(test, casekit_accept(write_shifted), CASE_OK);
}

CTEST_SUITE("casecmp",
            {"a_reorder_entry_is_accepted_only_between_two_reads", t_a_reorder_entry_is_accepted_only_between_two_reads},
            {"equal_transcripts_and_dumps_pass", t_equal_transcripts_and_dumps_pass},
            {"a_differing_dump_line_fails_the_case", t_a_differing_dump_line_fails_the_case},
            {"a_differing_step_fails_the_case", t_a_differing_step_fails_the_case},
            {"a_transcript_of_another_shape_fails", t_a_transcript_of_another_shape_fails},
            {"an_accepted_entry_matches_case_step_and_both_lines_exactly",
             t_an_accepted_entry_matches_case_step_and_both_lines_exactly},
            {"an_entry_that_differs_in_one_part_accepts_nothing", t_an_entry_that_differs_in_one_part_accepts_nothing},
            {"an_entry_for_another_step_accepts_nothing", t_an_entry_for_another_step_accepts_nothing},
            {"an_entry_accepts_one_line_only", t_an_entry_accepts_one_line_only})
