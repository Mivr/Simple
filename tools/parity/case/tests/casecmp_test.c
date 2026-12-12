#include <stdio.h>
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

static const char polls_old[] = "exchange viva t 200 GET /t?to=1 \n";
static const char polls_new[] = "exchange viva t 200 GET /t?to=1 \nexchange viva t 200 GET /t?to=2 \n";
static const char plain_lacks[] = "case c1 dump exchange\nold none\nnew exchange viva t 200 GET /t?to=2 \n";
static const char edge_lacks[] = "case c1 dump exchange poll-edge\nold none\nnew exchange viva t 200 GET /t?to=2 \n";
static const char cut_lacks[] = "case c1 dump exchange restart-cut\nold none\nnew exchange viva t 200 GET /t?to=2 \n";

static void t_a_line_one_side_lacks_is_accepted_only_by_a_classed_entry(ctest_t *test) {
    casekit_sides sides = {transcript, transcript, polls_old, polls_new};
    CHECK_EQ_I64(test, compare_with("", sides), CASECMP_FAIL);
    CHECK_EQ_I64(test, casekit_accept(plain_lacks), CASE_E_INVALID);
    CHECK_EQ_U64(test, casekit_counts().accepted, 0);
    CHECK_EQ_I64(test, compare_with(edge_lacks, sides), CASECMP_PASS);
    CHECK_EQ_U64(test, casekit_counts().accepted, 1);
    CHECK_EQ_I64(test, compare_with(cut_lacks, sides), CASECMP_PASS);
    CHECK_EQ_I64(test, compare_with(edge_lacks, (casekit_sides){transcript, transcript, polls_new, polls_old}), CASECMP_FAIL);
}

static void t_a_class_is_read_only_where_it_fits(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_accept("case c1 dump people poll-edge\nold none\nnew people 2 Bob\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange later\nold none\nnew exchange viva t 200 GET /t \n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange poll-edge\nold none\nnew none\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange poll-edge\nold none\nnew people 2 Bob\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange poll-edge\nold exchange viva t 200 GET /t?to=1 \n"
                                      "new exchange viva t 200 GET /t?to=2 \n"),
                 CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(), "accepted line 3: a poll-edge entry names a line one side lacks");
}

static void t_a_restart_cut_entry_may_pair_moved_writes(ctest_t *test) {
    static const char cut_swapped[] = "case c1 dump exchange restart-cut\nold exchange viva api.wallets 200 GET /api/wallets \n"
                                      "new exchange viva search 200 POST /search {} \n";
    CHECK_EQ_I64(test, casekit_accept(write_swapped), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept(cut_swapped), CASE_OK);
}

static const char lead_entry[] = "case c1 dump people lead CU8 the outcall sends each call at its next tick\nold people 2 Bob\nnew people 2 Bobby\n";

static void t_a_lead_entry_names_a_ruling_and_a_cause(ctest_t *test) {
    CHECK_EQ_I64(test, compare_with("case c1 step 2 lead CU10 two-tick outcall pacing\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n",
                                    (casekit_sides){transcript, changed_transcript, dump, dump}),
                 CASECMP_PASS);
    CHECK_EQ_I64(test, casekit_accept("case c1 step 2 later\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, compare_with(lead_entry, (casekit_sides){transcript, transcript, dump, changed_dump}), CASECMP_PASS);
    CHECK_EQ_U64(test, casekit_counts().accepted, 1);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump people lead CU8\nold people 2 Bob\nnew people 2 Bobby\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump people lead later cause\nold people 2 Bob\nnew people 2 Bobby\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump people lead CU cause\nold people 2 Bob\nnew people 2 Bobby\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump people lead CU8 cause\nold none\nnew people 2 Bobby\n"), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(),
                 "accepted line 3: a side of none (a line one side lacks) is allowed only in a poll-edge, restart-cut or lead entry, "
                 "on one side, the other an exchange");
}

static void t_a_lead_entry_may_name_an_exchange_one_side_lacks(ctest_t *test) {
    static const char lead_lacks[] = "case c1 dump exchange lead CU11 the harness never answers\nold none\nnew exchange viva t 200 GET /t?to=2 \n";
    static const char lead_swapped[] = "case c1 dump exchange lead CU11 the harness never answers\n"
                                       "old exchange viva api.wallets 200 GET /api/wallets \nnew exchange viva search 200 POST /search {} \n";
    casekit_sides sides = {transcript, transcript, polls_old, polls_new};
    CHECK_EQ_I64(test, compare_with(lead_lacks, sides), CASECMP_PASS);
    CHECK_EQ_U64(test, casekit_counts().accepted, 1);
    CHECK_EQ_I64(test, compare_with(lead_lacks, (casekit_sides){transcript, transcript, polls_new, polls_old}), CASECMP_FAIL);
    CHECK_EQ_I64(test, casekit_accept(lead_swapped), CASE_OK);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange lead CU11 cause\nold none\nnew none\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 step 2 lead CU11 cause\nold none\nnew 2 1 Refused: nope.\n"), CASE_E_INVALID);
}

static void t_lead_entries_may_name_at_most_five_cases(ctest_t *test) {
    static char text[2048];
    text[0] = 0;
    for (int count = 0; count < 6; count++) strcat(text, lead_entry);
    CHECK_EQ_I64(test, casekit_accept(text), CASE_OK);
    text[0] = 0;
    for (int count = 1; count <= 6; count++) {
        char head[128];
        CHECK(test, snprintf(head, sizeof head, "case c%d dump people lead CU8 cause\nold people 2 Bob\nnew people 2 Bobby\n", count) > 0);
        strcat(text, head);
    }
    CHECK_EQ_I64(test, casekit_accept(text), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(), "accepted line 16: lead entries name more than 5 cases");
}

static void t_the_lead_widening_stays_inside_the_lead_class(ctest_t *test) {
    static const char star[] = "case c1 dump * lead CU11 cause\nold none\nnew exchange viva t 200 GET /t?to=2 \n";
    static const char other_word[] = "case c1 dump exchange lead CU11 cause\nold exchange viva t 200 GET /t \nnew people 2 Bob\n";
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange\nold exchange viva t 200 GET /t \nnew none\n"), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(),
                 "accepted line 3: a side of none (a line one side lacks) is allowed only in a poll-edge, restart-cut or lead entry, "
                 "on one side, the other an exchange");
    CHECK_EQ_I64(test, casekit_accept("case c1 step 2\nold none\nnew 2 1 Refused: nope.\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept(write_swapped), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept(star), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(),
                 "accepted line 3: a lead dump entry names each line whole: its selector is the first word of every line it names");
    CHECK_EQ_I64(test, casekit_accept(other_word), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 step 2-4 lead CU11 cause\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n"), CASE_E_INVALID);
}

static const char repeat_old[] = "people 1 Ann\nexchange d1 q 200 POST /p {a}\nexchange d1 q 0 POST /p {a}\n";
static const char repeat_new[] = "people 1 Ann\nexchange d1 q 0 POST /p {a}\nexchange d1 q 200 POST /p {a}\nexchange d1 q 0 POST /p {a}\n";
static const char repeat_entry[] = "case c1 dump exchange unanswered-repeat 2\nold none\nnew exchange d1 q 0 POST /p {a}\n";

static void t_an_unanswered_repeat_skips_one_new_line(ctest_t *test) {
    casekit_sides sides = {transcript, transcript, repeat_old, repeat_new};
    CHECK_EQ_I64(test, compare_with("", sides), CASECMP_FAIL);
    CHECK_EQ_I64(test, compare_with(repeat_entry, sides), CASECMP_PASS);
    CHECK_EQ_U64(test, casekit_counts().accepted, 1);
    CHECK_EQ_I64(test, compare_with("case c1 dump exchange unanswered-repeat 4\nold none\nnew exchange d1 q 0 POST /p {a}\n", sides),
                 CASECMP_FAIL);
    CHECK_EQ_I64(test, compare_with(repeat_entry, (casekit_sides){transcript, transcript, repeat_new, repeat_new}), CASECMP_FAIL);
}

static void t_an_unanswered_repeat_needs_its_neighbour_and_matches_strictly(ctest_t *test) {
    static const char other_new[] = "people 1 Ann\nexchange d1 q 0 POST /p {b}\nexchange d1 q 200 POST /p {a}\nexchange d1 q 0 POST /p {a}\n";
    static const char other_entry[] = "case c1 dump exchange unanswered-repeat 2\nold none\nnew exchange d1 q 0 POST /p {b}\n";
    static const char changed_new[] = "people 1 Bo\nexchange d1 q 0 POST /p {a}\nexchange d1 q 200 POST /p {a}\nexchange d1 q 0 POST /p {a}\n";
    static const char with_people[] = "case c1 dump exchange unanswered-repeat 2\nold none\nnew exchange d1 q 0 POST /p {a}\n"
                                      "case c1 dump people\nold people 1 Ann\nnew people 1 Bo\n";
    CHECK_EQ_I64(test, compare_with(other_entry, (casekit_sides){transcript, transcript, repeat_old, other_new}), CASECMP_FAIL);
    CHECK_EQ_I64(test, compare_with(with_people, (casekit_sides){transcript, transcript, repeat_old, changed_new}), CASECMP_FAIL);
    CHECK_EQ_I64(test, compare_with("case c1 dump people\nold people 1 Ann\nnew people 1 Bo\n",
                                    (casekit_sides){transcript, transcript, "people 1 Ann\n", "people 1 Bo\n"}),
                 CASECMP_PASS);
}

static const char cold_poll[] = "exchange d1 q 200 POST /p {\"params\":[\"\",\"\"]}\n";
static const char warm_poll[] = "exchange d1 q 200 POST /p {\"params\":[\"w\",\"\"]}\n";
static const char warm_repeat[] = "case c1 dump exchange unanswered-repeat 4\nold none\nnew exchange d1 q 0 POST /p {\"params\":[\"w\",\"\"]}\n";

static void t_an_unanswered_repeat_looks_past_the_cold_poll(ctest_t *test) {
    static char old_dump[256];
    static char new_dump[256];
    static char other_dump[256];
    static char cold_dump[256];
    CHECK(test, snprintf(old_dump, sizeof old_dump, "people 1 Ann\n%s%s", warm_poll, cold_poll) > 0);
    CHECK(test, snprintf(new_dump, sizeof new_dump, "%sexchange d1 q 0 POST /p {\"params\":[\"w\",\"\"]}\n", old_dump) > 0);
    CHECK(test, snprintf(other_dump, sizeof other_dump, "people 1 Ann\nexchange d1 q 200 POST /p {\"params\":[\"v\",\"\"]}\n%s%s", cold_poll,
                         "exchange d1 q 0 POST /p {\"params\":[\"w\",\"\"]}\n") > 0);
    CHECK_EQ_I64(test, compare_with(warm_repeat, (casekit_sides){transcript, transcript, old_dump, new_dump}), CASECMP_PASS);
    CHECK_EQ_I64(test, compare_with(warm_repeat, (casekit_sides){transcript, transcript, "people 1 Ann\nexchange d1 q 200 POST /p {\"params\":[\"v\",\"\"]}\n"
                                                                 "exchange d1 q 200 POST /p {\"params\":[\"\",\"\"]}\n", other_dump}),
                 CASECMP_FAIL);
    CHECK(test, snprintf(cold_dump, sizeof cold_dump, "people 1 Ann\n%sexchange d1 q 0 POST /p {\"params\":[\"\",\"\"]}\n", cold_poll) > 0);
    CHECK_EQ_I64(test, compare_with("case c1 dump exchange unanswered-repeat 3\nold none\nnew exchange d1 q 0 POST /p {\"params\":[\"\",\"\"]}\n",
                                    (casekit_sides){transcript, transcript, "people 1 Ann\nexchange d1 q 200 POST /p {\"params\":[\"\",\"\"]}\n", cold_dump}),
                 CASECMP_FAIL);
}

static void t_an_unanswered_repeat_is_read_only_as_written(ctest_t *test) {
    CHECK_EQ_I64(test, casekit_accept(repeat_entry), CASE_OK);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange unanswered-repeat 2\nold exchange d1 q 0 POST /p {a}\nnew exchange d1 q 0 POST /p {a}\n"),
                 CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange unanswered-repeat 2\nold none\nnew exchange d1 q 200 POST /p {a}\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange unanswered-repeat 0\nold none\nnew exchange d1 q 0 POST /p {a}\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump people unanswered-repeat 2\nold none\nnew exchange d1 q 0 POST /p {a}\n"), CASE_E_INVALID);
    CHECK_EQ_I64(test, casekit_accept("case c1 dump exchange unanswered-repeat 2\nold none\nnew exchange d1 q 0 POST /p {a}\n"
                                      "case c1 dump exchange unanswered-repeat 3\nold none\nnew exchange d1 q 0 POST /p {a}\n"),
                 CASE_E_INVALID);
}

CTEST_SUITE("casecmp",
            {"an_unanswered_repeat_skips_one_new_line", t_an_unanswered_repeat_skips_one_new_line},
            {"an_unanswered_repeat_needs_its_neighbour_and_matches_strictly", t_an_unanswered_repeat_needs_its_neighbour_and_matches_strictly},
            {"an_unanswered_repeat_is_read_only_as_written", t_an_unanswered_repeat_is_read_only_as_written},
            {"an_unanswered_repeat_looks_past_the_cold_poll", t_an_unanswered_repeat_looks_past_the_cold_poll},
            {"a_lead_entry_may_name_an_exchange_one_side_lacks", t_a_lead_entry_may_name_an_exchange_one_side_lacks},
            {"the_lead_widening_stays_inside_the_lead_class", t_the_lead_widening_stays_inside_the_lead_class},
            {"a_lead_entry_names_a_ruling_and_a_cause", t_a_lead_entry_names_a_ruling_and_a_cause},
            {"lead_entries_may_name_at_most_five_cases", t_lead_entries_may_name_at_most_five_cases},
            {"a_line_one_side_lacks_is_accepted_only_by_a_classed_entry", t_a_line_one_side_lacks_is_accepted_only_by_a_classed_entry},
            {"a_class_is_read_only_where_it_fits", t_a_class_is_read_only_where_it_fits},
            {"a_restart_cut_entry_may_pair_moved_writes", t_a_restart_cut_entry_may_pair_moved_writes},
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
