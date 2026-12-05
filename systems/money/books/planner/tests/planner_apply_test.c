#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

static uint32_t made_count(uint32_t processed) {
    uint32_t made = 0, word = 0;
    for (uint32_t index = 0; index < processed; index++) {
        planner_outcome outcome = direct_applied(index, &word);
        if (outcome.failure == PLANNER_FAIL_NONE) made++;
    }
    return made;
}

static void t_apply_makes_the_certain_matches_once(ctest_t *test) {
    const books_answered *answered;
    uint32_t word = 0;
    CHECK_EQ_U64(test, scene_open(), true);
    CHECK_EQ_U64(test, scene_old_month(), true);
    answered = direct_apply("2026-11-01", 0);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, answered->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_I64(test, answered->count, 9);
    CHECK_EQ_I64(test, answered->item, 9);
    CHECK_EQ_I64(test, answered->month_day, scene_day("2026-11-01"));
    CHECK_EQ_U64(test, made_count(9), 8);
    CHECK_EQ_U64(test, direct_applied(0, &word).match, 1);
    CHECK_EQ_U64(test, word & 0x3FFFu, 0);
    CHECK_EQ_U64(test, direct_applied(1, &word).failure, PLANNER_FAIL_SKIPPED);
    CHECK_EQ_U64(test, direct_applied(8, &word).match, 8);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 17);
    CHECK_EQ_U64(test, direct_count(BANK_PAYREQ_PAYMENT_MARKED), 1);
    CHECK_EQ_U64(test, money_bank_request_of(scene_bank(), 1)->status, MONEY_BANK_PAID);
    CHECK_EQ_U64(test, scene_matches()->n_matches, 8);
    answered = direct_apply("2026-11-01", 0);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, answered->count, 0);
    CHECK_EQ_I64(test, answered->item, 0);
    CHECK_EQ_I64(test, direct_total(), 1);
    CHECK_EQ_U64(test, direct_answer_text().len, 0);
}

static void t_an_applied_word_names_its_item_and_rule(ctest_t *test) {
    rules_item item;
    uint32_t word = 0;
    planner_outcome outcome;
    CHECK_EQ_U64(test, scene_open(), true);
    CHECK_EQ_U64(test, scene_old_month(), true);
    (void)direct_apply("2026-11-01", 0);
    outcome = direct_applied(5, &word);
    CHECK(test, planner_item_of(scene_book(), word, &item));
    CHECK_EQ_I64(test, item.item, 11);
    CHECK_EQ_I64(test, item.source, BOOKS_FROM_BANK);
    CHECK_EQ_I64(test, item.candidates[0].rule, RULES_REQUEST_BY_IBAN);
    CHECK_EQ_I64(test, item.candidates[0].ref_count, 1);
    CHECK_EQ_I64(test, item.candidates[0].refs[0], 1);
    CHECK_EQ_I64(test, outcome.match, 5);
    CHECK_EQ_I64(test, outcome.note, PLANNER_NOTE_PAID);
    CHECK_EQ_I64(test, outcome.member, 1);
    outcome = direct_applied(7, &word);
    CHECK_EQ_U64(test, planner_item_of(scene_book(), word, &item), true);
    CHECK_EQ_I64(test, item.source, BOOKS_FROM_CASH);
    CHECK_EQ_I64(test, item.item, 4);
    CHECK_EQ_I64(test, item.candidates[0].rule, RULES_LINKED_INVOICES);
    CHECK_EQ_I64(test, outcome.match, 7);
    CHECK_EQ_U64(test, planner_item_of(scene_book(), 0, &item), true);
    CHECK_EQ_I64(test, item.item, 1);
    CHECK_EQ_I64(test, item.candidates[0].rule, RULES_FEE_ROW);
}

static bool closed_pairs(uint32_t pairs) {
    if (!scene_open() || !scene_match_world() || !scene_close_month("2026-11-01")) return false;
    for (uint32_t pair = 1; pair <= pairs; pair++) {
        int64_t cents = (int64_t)pair * 100;
        if (scene_line(1, "2026-11-30", cents, SCENE_KIND_OWN_TRANSFER) == 0) return false;
        if (scene_line(2, "2026-12-01", -cents, SCENE_KIND_OWN_TRANSFER) == 0) return false;
    }
    return true;
}

static void t_apply_reports_refused_matches_and_closed_months(ctest_t *test) {
    const books_answered *answered;
    planner_outcome outcome;
    uint32_t word = 0;
    CHECK(test, closed_pairs(1));
    answered = direct_apply("2026-12-01", 2);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, answered->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_I64(test, answered->account, 2);
    CHECK_EQ_I64(test, answered->count, 1);
    CHECK_EQ_I64(test, answered->item, 1);
    CHECK_EQ_I64(test, direct_total(), 1);
    outcome = direct_applied(0, &word);
    CHECK_EQ_I64(test, outcome.failure, PLANNER_FAIL_CLOSED);
    CHECK_EQ_I64(test, outcome.member, 0);
    answered = direct_apply("2026-11-01", 0);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, answered->outcome, BOOKS_OUTCOME_REFUSED);
    CHECK_EQ_I64(test, answered->refusal, PLANNER_FAIL_CLOSED);
    CHECK_EQ_I64(test, answered->month_day, scene_day("2026-11-01"));
    CHECK_EQ_I64(test, direct_total(), 1);
    CHECK_EQ_I64(test, direct_answer_text().len, 0);
}

static void t_apply_makes_at_most_two_hundred_matches(ctest_t *test) {
    const books_answered *answered;
    uint32_t word = 0;
    CHECK(test, closed_pairs(205));
    answered = direct_apply("2026-12-01", 2);
    CHECK(test, direct_sound() && answered->count == 205 && answered->item == PLANNER_APPLY_MAX);
    CHECK_EQ_U64(test, direct_answer_text().len, PLANNER_APPLY_MAX * PLANNER_APPLY_LINE_BYTES);
    CHECK_EQ_U64(test, direct_applied(199, &word).failure, PLANNER_FAIL_CLOSED);
    CHECK_EQ_U64(test, direct_total(), 1);
}

static bool fee_lines(uint32_t count) {
    if (!scene_open() || !scene_match_world()) return false;
    for (uint32_t line = 1; line <= count; line++) {
        if (scene_line(1, "2026-11-10", -40, SCENE_KIND_FEE) != line) return false;
    }
    return true;
}

static void t_apply_stops_at_sixty_four_records_for_the_next_call(ctest_t *test) {
    const books_answered *answered;
    CHECK(test, fee_lines(40));
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, direct_sound() && answered->count == 40 && answered->item == 32);
    CHECK_EQ_U64(test, made_count(32), 32);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), PLANNER_RECORDS_MAX);
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, direct_sound() && answered->count == 8 && answered->item == 8);
    CHECK_EQ_U64(test, made_count(8), 8);
    CHECK_EQ_U64(test, scene_matches()->n_matches, 40);
}

static void t_apply_without_reads_is_broken(ctest_t *test) {
    CHECK(test, fee_lines(2));
    direct_drop_reads(true);
    CHECK_EQ_U64(test, direct_apply("2026-11-01", 0)->outcome, BOOKS_OUTCOME_BROKEN);
    CHECK(test, direct_sound() && direct_total() == 1);
}

CTEST_SUITE("planner_apply", {"apply_makes_the_certain_matches_once", t_apply_makes_the_certain_matches_once},
            {"an_applied_word_names_its_item_and_rule", t_an_applied_word_names_its_item_and_rule},
            {"apply_reports_refused_matches_and_closed_months", t_apply_reports_refused_matches_and_closed_months},
            {"apply_makes_at_most_two_hundred_matches", t_apply_makes_at_most_two_hundred_matches},
            {"apply_stops_at_sixty_four_records_for_the_next_call",
             t_apply_stops_at_sixty_four_records_for_the_next_call},
            {"apply_without_reads_is_broken", t_apply_without_reads_is_broken})
