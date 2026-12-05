#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

static const books_match_member one_line[] = {{0, 1, BOOKS_MEMBER_LINE, 0, {0}}};

static bool one_fee_line(int64_t cents) {
    if (!scene_open() || !scene_match_world()) return false;
    return scene_line(1, "2026-11-03", cents, SCENE_KIND_FEE) == 1;
}

static bool fee_refused_as(uint8_t refusal, uint32_t reopens, uint32_t total) {
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    const books_answered *answered = direct_match(one_line, 1, &fee);
    if (!direct_sound() || answered->outcome != BOOKS_OUTCOME_REFUSED || direct_total() != total) return false;
    return answered->refusal == refusal && answered->reopens == reopens;
}

static void t_counts_past_their_arrays_stay_in_bounds(ctest_t *test) {
    CHECK(test, one_fee_line(-500));
    scene_book()->n_lines = UINT32_MAX;
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_STATEMENT, 9, BOOKS_VOID_OTHER)->refusal, PLANNER_FAIL_REJECTED);
    CHECK(test, direct_sound() && direct_count(BOOKS_BANKBOOK_REJECTED) == 1);
    CHECK_EQ_U64(test, direct_apply("2026-11-01", 0)->outcome, BOOKS_OUTCOME_DONE);
    CHECK(test, direct_sound());
    CHECK(test, one_fee_line(-500));
    scene_matches()->n_members = UINT32_MAX;
    scene_matches()->n_matches = UINT32_MAX;
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_LINE, 1, BOOKS_VOID_OTHER)->outcome, BOOKS_OUTCOME_DONE);
    CHECK(test, direct_sound());
    CHECK(test, one_fee_line(-500));
    scene_invoices()->n_records = UINT32_MAX;
    scene_bank()->n_requests = UINT32_MAX;
    CHECK_EQ_U64(test, direct_apply("2026-11-01", 0)->outcome, BOOKS_OUTCOME_DONE);
    CHECK(test, direct_sound());
}

static void t_extreme_stored_amounts_are_refused(ctest_t *test) {
    CHECK(test, one_fee_line(INT64_MAX));
    CHECK(test, fee_refused_as(PLANNER_FAIL_SIGN, 0, 1));
    CHECK(test, one_fee_line(INT64_MIN));
    CHECK(test, fee_refused_as(PLANNER_FAIL_HELD, 0, 1));
    CHECK(test, one_fee_line(INT64_MIN + 1));
    CHECK(test, fee_refused_as(PLANNER_FAIL_REJECTED, BOOKS_RECON_REJECT_BAD_FIELD, 2));
    CHECK_EQ_U64(test, scene_matches()->n_matches, 0);
}

static void t_a_sum_past_the_largest_amount_is_unbalanced(ctest_t *test) {
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    fee.reason_cents_given = 1;
    fee.reason_cents = 100;
    CHECK(test, one_fee_line(INT64_MAX));
    CHECK_EQ_U64(test, direct_match(one_line, 1, &fee)->refusal, PLANNER_FAIL_UNBALANCED);
    CHECK(test, direct_sound() && direct_total() == 1);
}

static void t_extreme_stored_days_do_not_overflow(ctest_t *test) {
    rules_item item;
    CHECK(test, one_fee_line(-500));
    scene_book()->lines[0].line.booked_day = INT32_MIN;
    CHECK(test, fee_refused_as(PLANNER_FAIL_REJECTED, BOOKS_RECON_REJECT_NOT_USABLE, 2));
    CHECK(test, planner_item_of(scene_book(), 1u << 14, &item) && item.candidates[0].night == INT32_MIN);
    scene_book()->lines[0].line.booked_day = INT32_MAX;
    CHECK(test, fee_refused_as(PLANNER_FAIL_REJECTED, BOOKS_RECON_REJECT_NOT_USABLE, 2));
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_LINE, 1, BOOKS_VOID_OTHER)->outcome, BOOKS_OUTCOME_DONE);
    CHECK(test, direct_sound());
}

static void t_a_long_stored_label_keeps_the_note_whole(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_member(BOOKS_MEMBER_INVOICE, 1)};
    scene_why none = scene_reason(0);
    books_bankbook_account_set *account;
    CHECK(test, one_fee_line(-3000));
    account = &scene_book()->accounts[0];
    memset(account->label, 'x', sizeof account->label);
    account->label_len = UINT8_MAX;
    CHECK_EQ_U64(test, scene_invoice(3000, INVOICES_KIND_INVOICE, "N7", NULL), 1);
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->outcome, BOOKS_OUTCOME_DONE);
    CHECK(test, direct_sound() && direct_count(INVOICES_SET_PAYMENT) == 1);
    CHECK_EQ_U64(test, direct_note_of(1), PLANNER_NOTE_BANK);
}

static void t_a_request_without_a_person_is_refused_by_its_owner(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_member(BOOKS_MEMBER_INVOICE, 1)};
    scene_why none = scene_reason(0);
    CHECK(test, one_fee_line(-3000));
    CHECK_EQ_U64(test, scene_invoice(3000, INVOICES_KIND_INVOICE, "N7", NULL), 1);
    direct_person(0);
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->reopens, BOOKS_RECON_REJECT_BAD_FIELD);
    CHECK(test, direct_sound() && direct_count(INVOICES_SET_PAYMENT) == 0 && direct_count(BOOKS_RECON_REJECTED) == 1);
    CHECK_EQ_U64(test, direct_void(BOOKS_VOID_LINE, 1, BOOKS_VOID_OTHER)->reopens, BOOKS_BANKBOOK_REJECT_BAD_FIELD);
    CHECK(test, direct_sound() && direct_count(BOOKS_BANKBOOK_VOIDED) == 0);
    CHECK_EQ_U64(test, direct_apply("2026-11-01", 0)->count, 1);
    CHECK(test, direct_sound() && direct_count(BOOKS_RECON_MEMBER_ADDED) == 0);
    direct_person(SCENE_PERSON);
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->outcome, BOOKS_OUTCOME_DONE);
}

CTEST_SUITE("planner_stored", {"counts_past_their_arrays_stay_in_bounds", t_counts_past_their_arrays_stay_in_bounds},
            {"extreme_stored_amounts_are_refused", t_extreme_stored_amounts_are_refused},
            {"a_sum_past_the_largest_amount_is_unbalanced", t_a_sum_past_the_largest_amount_is_unbalanced},
            {"extreme_stored_days_do_not_overflow", t_extreme_stored_days_do_not_overflow},
            {"a_long_stored_label_keeps_the_note_whole", t_a_long_stored_label_keeps_the_note_whole},
            {"a_request_without_a_person_is_refused_by_its_owner",
             t_a_request_without_a_person_is_refused_by_its_owner})
