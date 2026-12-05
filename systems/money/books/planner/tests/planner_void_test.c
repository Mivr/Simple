#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

static bool small_books(void) {
    if (!scene_open() || !scene_match_world()) return false;
    if (scene_line(1, "2026-11-03", -2000, SCENE_KIND_FEE) != 1) return false;
    if (scene_line(1, "2026-11-04", 3000, SCENE_KIND_TRANSFER_IN) != 2) return false;
    if (scene_line(2, "2026-11-05", -1000, SCENE_KIND_FEE) != 3) return false;
    if (scene_line(1, "2026-10-20", -700, SCENE_KIND_FEE) != 4) return false;
    if (scene_settle(1, BOOKS_REASON_FEE) != 1 || scene_settle(4, BOOKS_REASON_FEE) != 2) return false;
    return scene_close_month("2026-10-01");
}

static bool refused_with(uint8_t refusal, uint32_t match) {
    const books_answered *answered = direct_answer();
    if (!direct_sound() || answered->outcome != BOOKS_OUTCOME_REFUSED || answered->refusal != refusal) return false;
    return answered->match == match;
}

static void t_void_is_refused_for_a_matched_line(ctest_t *test) {
    books_bankbook_rejected rejected;
    CHECK(test, small_books());
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_LINE, 1, BOOKS_VOID_DUPLICATE)->subject, 1);
    CHECK_EQ_U64(test, refused_with(PLANNER_FAIL_IN_MATCH, 1), true);
    CHECK_EQ_I64(test, direct_total(), 1);
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_LINE, 4, BOOKS_VOID_DUPLICATE)->subject, 4);
    CHECK(test, refused_with(PLANNER_FAIL_IN_MATCH, 2));
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_STATEMENT, 2, BOOKS_VOID_WRONG_IMPORT)->reopens, BOOKS_BANKBOOK_REJECT_CLOSED);
    CHECK(test, refused_with(PLANNER_FAIL_REJECTED, 0));
    CHECK_EQ_I64(test, direct_answer()->month_day, scene_day("2026-10-01"));
    CHECK(test, direct_find(BOOKS_BANKBOOK_REJECTED, 0, &rejected, sizeof rejected));
    CHECK_EQ_I64(test, rejected.subject, 2);
    CHECK_EQ_I64(test, rejected.request, BOOKS_REQUEST_VOID);
    CHECK_EQ_I64(test, rejected.reason, BOOKS_BANKBOOK_REJECT_CLOSED);
    CHECK_EQ_I64(test, direct_unmatch(2, "wrong")->month_day, scene_day("2026-10-20"));
    CHECK_EQ_U64(test, refused_with(PLANNER_FAIL_CLOSED, 2), true);
    CHECK_EQ_I64(test, direct_total(), 1);
    direct_drop_reads(true);
    CHECK_EQ_U64(test, direct_unmatch(1, "wrong")->outcome, BOOKS_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_LINE, 2, BOOKS_VOID_OTHER)->outcome, BOOKS_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, direct_total(), 1);
    direct_drop_reads(false);
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_LINE, 2, BOOKS_VOID_OTHER)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, direct_count(BOOKS_BANKBOOK_VOIDED), 1);
    CHECK_EQ_U64(test, bankbook_line_of(scene_book(), 2)->void_reason, BOOKS_VOID_OTHER);
}

static void t_a_dissolved_line_can_be_voided(ctest_t *test) {
    books_recon_dissolved dissolved;
    const books_answered *answered;
    char fact[sizeof dissolved + 8] = {0};
    CHECK(test, small_books());
    answered = direct_unmatch(1, "wrong");
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, answered->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_I64(test, answered->match, 1);
    CHECK_EQ_I64(test, answered->count, 2);
    CHECK_EQ_I64(test, answered->reason, BOOKS_REASON_FEE);
    CHECK(test, direct_find(BOOKS_RECON_DISSOLVED, 0, fact, sizeof dissolved + 5));
    memcpy(&dissolved, fact, sizeof dissolved);
    CHECK_EQ_I64(test, dissolved.match, 1);
    CHECK_EQ_I64(test, dissolved.person, SCENE_PERSON);
    CHECK_EQ_I64(test, dissolved.reason_len, 5);
    CHECK_EQ_STR(test, fact + sizeof dissolved, "wrong");
    CHECK(test, (recon_match_of(scene_matches(), 1)->flags & RECON_MATCH_DISSOLVED) != 0);
    CHECK_EQ_U64(test, direct_unmatch(1, "wrong")->outcome, BOOKS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, refused_with(PLANNER_FAIL_DISSOLVED, 1), true);
    CHECK_EQ_I64(test, direct_total(), 1);
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_LINE, 1, BOOKS_VOID_DUPLICATE)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, bankbook_line_of(scene_book(), 1)->void_reason, BOOKS_VOID_DUPLICATE);
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_LINE, 1, BOOKS_VOID_OTHER)->refusal, PLANNER_FAIL_ALREADY_VOIDED);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, direct_total(), 1);
}

static void t_void_takes_a_statement_with_its_lines(ctest_t *test) {
    books_bankbook_voided voided;
    CHECK_EQ_U64(test, scene_open(), true);
    CHECK_EQ_U64(test, scene_match_world(), true);
    CHECK_EQ_U64(test, scene_line(2, "2026-11-05", -1000, SCENE_KIND_FEE), 1);
    CHECK_EQ_U64(test, scene_line(2, "2026-11-06", 1000, SCENE_KIND_TRANSFER_IN), 2);
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_STATEMENT, 2, BOOKS_VOID_WRONG_IMPORT)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_I64(test, direct_answer()->what, BOOKS_VOID_STATEMENT);
    CHECK_EQ_I64(test, direct_answer()->subject, 2);
    CHECK(test, direct_find(BOOKS_BANKBOOK_VOIDED, 0, &voided, sizeof voided));
    CHECK_EQ_I64(test, voided.target, 2);
    CHECK_EQ_I64(test, voided.what, BOOKS_VOID_STATEMENT);
    CHECK_EQ_I64(test, voided.reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bankbook_statement(scene_book(), 2)->void_reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bankbook_line_of(scene_book(), 2)->void_reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_STATEMENT, 2, BOOKS_VOID_WRONG_IMPORT)->refusal, PLANNER_FAIL_ALREADY_VOIDED);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, direct_total(), 1);
}

static void t_a_statement_with_a_matched_line_names_the_line(ctest_t *test) {
    CHECK(test, small_books());
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_STATEMENT, 1, BOOKS_VOID_OTHER)->subject, 1);
    CHECK(test, refused_with(PLANNER_FAIL_IN_MATCH, 1) && direct_answer()->what == BOOKS_VOID_STATEMENT);
}

static void t_a_void_or_dissolve_refused_by_its_owner_stores_the_rejection(ctest_t *test) {
    books_recon_rejected rejected;
    CHECK(test, small_books());
    CHECK_EQ_U64(test, direct_void(3, 2, BOOKS_VOID_OTHER)->reopens, BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK(test, refused_with(PLANNER_FAIL_REJECTED, 0) && direct_count(BOOKS_BANKBOOK_REJECTED) == 1);
    CHECK_EQ_U64(test, direct_answer()->what, 0);
    CHECK_EQ_U64(test, direct_unmatch(9, "wrong")->reopens, BOOKS_RECON_REJECT_UNKNOWN);
    CHECK(test, refused_with(PLANNER_FAIL_REJECTED, 9) && direct_find(BOOKS_RECON_REJECTED, 0, &rejected, sizeof rejected));
    CHECK(test, rejected.match == 9 && rejected.request == BOOKS_REQUEST_UNMATCH);
}

CTEST_SUITE("planner_void", {"void_is_refused_for_a_matched_line", t_void_is_refused_for_a_matched_line},
            {"a_dissolved_line_can_be_voided", t_a_dissolved_line_can_be_voided},
            {"void_takes_a_statement_with_its_lines", t_void_takes_a_statement_with_its_lines},
            {"a_statement_with_a_matched_line_names_the_line", t_a_statement_with_a_matched_line_names_the_line},
            {"a_void_or_dissolve_refused_by_its_owner_stores_the_rejection",
             t_a_void_or_dissolve_refused_by_its_owner_stores_the_rejection})
