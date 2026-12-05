#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

enum { ROOM_LINKED = 31, ROOM_INVOICE_CENTS = 100, ROOM_OLD_LINE_CENTS = 100000, ROOM_APPLY_BOUND = 47872 };

static uint32_t made_in(uint32_t processed) {
    uint32_t made = 0, word = 0;
    for (uint32_t index = 0; index < processed; index++) {
        if (direct_applied(index, &word).failure == PLANNER_FAIL_NONE) made++;
    }
    return made;
}

static bool answered_as(const books_answered *answered, uint32_t count, uint32_t item) {
    return direct_sound() && answered->count == count && answered->item == item;
}

static bool capped_lines(uint32_t count) {
    for (uint32_t made = 0; made < count; made++) {
        uint32_t line = scene_line(1, "2026-11-10", -1000, SCENE_KIND_FEE);
        if (line == 0 || !scene_hold(line, RECON_SUBJECT_MATCHES_MAX, 1)) return false;
    }
    return true;
}

static bool good_lines(uint32_t count) {
    for (uint32_t made = 0; made < count; made++) {
        if (scene_line(1, "2026-11-10", -40, SCENE_KIND_FEE) == 0) return false;
    }
    return true;
}

static bool held_before(uint32_t matches, uint32_t reasons) {
    while (matches > 0u) {
        uint32_t here = matches < RECON_SUBJECT_MATCHES_MAX ? matches : RECON_SUBJECT_MATCHES_MAX;
        uint32_t line = scene_line(1, "2026-10-10", -ROOM_OLD_LINE_CENTS, SCENE_KIND_FEE);
        if (line == 0 || !scene_hold(line, here, reasons)) return false;
        matches -= here;
    }
    return true;
}

static bool linked_entry(void) {
    uint32_t entry = scene_cash("2026-11-20", -ROOM_LINKED * ROOM_INVOICE_CENTS, LEDGER_SHARED_KIND_EXPENSE,
                                LEDGER_SHARED_CATEGORY_SUPPLIES);
    for (uint32_t made = 0; made < ROOM_LINKED; made++) {
        uint32_t invoice = scene_invoice(ROOM_INVOICE_CENTS, INVOICES_KIND_INVOICE, NULL, NULL);
        if (entry == 0 || invoice == 0 || !scene_link(invoice, INVOICES_PAID_BY_LEDGER, entry)) return false;
    }
    return true;
}

static bool all_refused_full(uint32_t first_word, uint32_t count) {
    uint32_t word = 0;
    for (uint32_t index = 0; index < count; index++) {
        planner_outcome outcome = direct_applied(index, &word);
        if (outcome.failure != PLANNER_FAIL_REJECTED || outcome.member != 0u) return false;
        if (outcome.aux != BOOKS_RECON_REJECT_FULL || word != first_word + index) return false;
    }
    return true;
}

static void t_an_apply_passes_64_failing_items(ctest_t *test) {
    const books_answered *answered;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, capped_lines(63) && good_lines(10));
    CHECK_EQ_U64(test, scene_matches()->n_matches, 63u * RECON_SUBJECT_MATCHES_MAX);
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, direct_sound());
    CHECK_EQ_I64(test, answered->count, 73);
    CHECK_EQ_I64(test, answered->item, 73);
    CHECK(test, all_refused_full(0, 63));
    CHECK_EQ_U64(test, made_in(73), 10);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_REJECTED), 63);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 20);
    CHECK_EQ_U64(test, scene_matches()->n_matches, 63u * RECON_SUBJECT_MATCHES_MAX + 10u);
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, answered_as(answered, 63, 63));
    CHECK_EQ_U64(test, made_in(63), 0);
}

static void t_rejections_take_no_room_from_members(ctest_t *test) {
    const books_answered *answered;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, capped_lines(4) && good_lines(40));
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, direct_sound());
    CHECK_EQ_I64(test, answered->count, 44);
    CHECK_EQ_I64(test, answered->item, 36);
    CHECK_EQ_U64(test, made_in(36), 32);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_REJECTED), 4);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), PLANNER_RECORDS_MAX);
    CHECK_EQ_U64(test, direct_total(), PLANNER_RECORDS_MAX + 4u + 1u);
}

static void t_a_rejection_past_the_64th_of_a_step_is_answered_not_stored(ctest_t *test) {
    const books_answered *answered;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, held_before(RECON_MATCHES_CAP, 1) && good_lines(70));
    CHECK_EQ_U64(test, scene_matches()->n_matches, RECON_MATCHES_CAP);
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, direct_sound());
    CHECK_EQ_I64(test, answered->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_I64(test, answered->count, 70);
    CHECK_EQ_I64(test, answered->item, 70);
    CHECK_EQ_U64(test, direct_answer_text().len, 70u * PLANNER_APPLY_LINE_BYTES);
    CHECK(test, all_refused_full(65, 70));
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_REJECTED), PLANNER_RECORDS_MAX);
    CHECK_EQ_U64(test, direct_total(), PLANNER_RECORDS_MAX + 1u);
    CHECK_EQ_U64(test, scene_matches()->n_rejected, PLANNER_RECORDS_MAX);
}

static void t_an_incomplete_match_is_held_on_the_next_call(ctest_t *test) {
    const books_answered *answered;
    uint32_t word = 0;
    planner_outcome outcome;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, held_before(1279, 31));
    CHECK(test, held_before(1, 30));
    CHECK(test, good_lines(1));
    CHECK_EQ_U64(test, scene_matches()->n_members, RECON_MEMBERS_CAP - 1u);
    answered = direct_apply("2026-11-01", 0);
    outcome = direct_applied(0, &word);
    CHECK(test, answered_as(answered, 1, 1));
    CHECK_EQ_U64(test, outcome.failure, PLANNER_FAIL_INCOMPLETE);
    CHECK_EQ_U64(test, outcome.member, 1);
    CHECK_EQ_U64(test, outcome.match, 1281);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 1);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_REJECTED), 1);
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, answered_as(answered, 0, 0));
    CHECK_EQ_U64(test, direct_total(), 1);
}

static void t_thirty_three_failures_no_longer_stop_a_32_member_item(ctest_t *test) {
    const books_answered *answered;
    uint32_t word = 0;
    CHECK(test, scene_open() && scene_match_world());
    CHECK(test, capped_lines(33) && linked_entry());
    answered = direct_apply("2026-11-01", 0);
    CHECK(test, direct_sound());
    CHECK_EQ_I64(test, answered->count, 34);
    CHECK_EQ_I64(test, answered->item, 34);
    CHECK(test, all_refused_full(0, 33));
    CHECK_EQ_U64(test, direct_applied(33, &word).failure, PLANNER_FAIL_NONE);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 32);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_REJECTED), 33);
}

static void t_the_step_bound_of_apply_is_unchanged(ctest_t *test) {
    CHECK(test, scene_open());
    CHECK_EQ_U64(test, evplan_step_bound(scene_plan(), 0, BOOKS_APPLY_SUGGESTIONS, false), ROOM_APPLY_BOUND);
}

CTEST_SUITE("planner_room", {"an_apply_passes_64_failing_items", t_an_apply_passes_64_failing_items},
            {"rejections_take_no_room_from_members", t_rejections_take_no_room_from_members},
            {"a_rejection_past_the_64th_of_a_step_is_answered_not_stored",
             t_a_rejection_past_the_64th_of_a_step_is_answered_not_stored},
            {"an_incomplete_match_is_held_on_the_next_call", t_an_incomplete_match_is_held_on_the_next_call},
            {"thirty_three_failures_no_longer_stop_a_32_member_item",
             t_thirty_three_failures_no_longer_stop_a_32_member_item},
            {"the_step_bound_of_apply_is_unchanged", t_the_step_bound_of_apply_is_unchanged})
