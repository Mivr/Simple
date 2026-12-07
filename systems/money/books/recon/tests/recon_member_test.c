#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

static bool october(void) {
    world_setup();
    return world_line(WORLD_MAIN, "2026-10-05", -24580) == 1 &&
           world_invoice(INVOICES_KIND_INVOICE, 24580, WORLD_EUR) == 1 &&
           world_cash("2026-10-09", LEDGER_SHARED_OUT, 3250) == 1 && recon_world_request(5000, MONEY_BANK_REQUESTED) == 1;
}

static uint8_t add(const books_recon_member_added *member) {
    return world_add(member);
}

static bool opened_with_line(void) {
    books_recon_member_added line = world_member(0, BOOKS_MEMBER_LINE, 1, -24580);
    return october() && add(&line) == WORLD_ACCEPTED;
}

static void t_a_first_money_member_opens_match_one(ctest_t *test) {
    books_recon_member_added line = world_member(0, BOOKS_MEMBER_LINE, 1, -24580);
    books_recon_member_added invoice = world_member(1, BOOKS_MEMBER_INVOICE, 1, 24580);
    recon_candidate candidate;
    books_recon_member_added fact;
    static recon_draft draft;
    CHECK(test, october());
    candidate = world_candidate(&line, NULL);
    CHECK_EQ_U64(test, recon_member_check(world_reads(), &draft, &candidate, &fact), RECON_VALID);
    CHECK_EQ_U64(test, fact.match, 1);
    CHECK_EQ_I64(test, fact.night, recon_world_day("2026-10-05"));
    world_fold_member(&fact, NULL);
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->month_day, recon_world_day("2026-10-01"));
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->opened_by, WORLD_PERSON);
    CHECK_EQ_U64(test, add(&invoice), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->n_members, 2);
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->flags, RECON_MATCH_BALANCED);
    CHECK_EQ_I64(test, recon_match_of(world_book(), 1)->sum_cents, 0);
}

static void t_a_rejection_carries_what_was_received(ctest_t *test) {
    books_recon_member_added invoice = world_member(7, BOOKS_MEMBER_INVOICE, 1, 100);
    books_recon_rejected rejected;
    CHECK(test, october());
    CHECK_EQ_U64(test, add(&invoice), BOOKS_RECON_REJECT_UNKNOWN);
    rejected = recon_rejected_member(&invoice, BOOKS_RECON_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, rejected.match, 7);
    CHECK_EQ_U64(test, rejected.ref, 1);
    CHECK_EQ_U64(test, rejected.request, BOOKS_REQUEST_MATCH);
    CHECK_EQ_U64(test, rejected.reason, BOOKS_RECON_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, rejected.kind, BOOKS_MEMBER_INVOICE);
    CHECK_EQ_U64(test, world_book()->n_rejected, 1);
}

static void t_fields_outside_the_table_are_bad(ctest_t *test) {
    books_recon_member_added member = world_member(0, BOOKS_MEMBER_LINE, 1, -100);
    CHECK(test, october());
    member.kind = 0;
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    member.kind = 6;
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    member = world_member(0, BOOKS_MEMBER_LINE, 1, -100);
    member.reason = BOOKS_REASON_FEE;
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    member = world_member(0, BOOKS_MEMBER_LINE, 0, -100);
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    member = world_member(0, BOOKS_MEMBER_LINE, 1, 0);
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    member = world_member(0, BOOKS_MEMBER_LINE, 1, -100);
    member.night = recon_world_day("2026-10-05");
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    member = world_member(0, BOOKS_MEMBER_LINE, 1, -100);
    member.note_len = 4;
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
}

static uint8_t add_at(const books_recon_member_added *member, int64_t seconds) {
    recon_candidate candidate = world_candidate(member, NULL);
    books_recon_member_added fact;
    static recon_draft draft;
    candidate.seconds = seconds;
    return recon_member_check(world_reads(), &draft, &candidate, &fact);
}

static void t_who_when_and_reserved_bytes_are_checked(ctest_t *test) {
    books_recon_member_added member = world_member(0, BOOKS_MEMBER_LINE, 1, -100);
    CHECK(test, october());
    member.person = 0;
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    member = world_member(0, BOOKS_MEMBER_LINE, 1, -100);
    CHECK_EQ_U64(test, add_at(&member, 0), BOOKS_RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, add_at(&member, INT64_MIN), BOOKS_RECON_REJECT_BAD_FIELD);
    member.reserved[6] = 1;
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    member = world_member(0, BOOKS_MEMBER_LINE, 1, -100);
    member.text_missing = 1;
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    member = world_member(0, BOOKS_MEMBER_LINE, 1, -10000000001);
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, world_book()->n_matches, 0);
}

static void t_reason_fields_follow_the_table(ctest_t *test) {
    books_recon_member_added reason = world_reason(1, BOOKS_REASON_FEE, 30);
    CHECK(test, opened_with_line());
    reason.reason = 0;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason.reason = BOOKS_REASON_MAX + 1;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_FEE, 30);
    reason.ref = 1;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_FEE, 0);
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_FEE, 30);
    reason.undocumented = BOOKS_UNDOCUMENTED_PURCHASE;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_UNDOCUMENTED, 30);
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason.undocumented = 4;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_FEE, 30);
    reason.note_len = 3;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_OTHER, 30);
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason.note_len = RECON_NOTE_MAX + 1;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
}

static void t_nights_and_payees_follow_the_table(ctest_t *test) {
    books_recon_member_added reason = world_reason(1, BOOKS_REASON_CARD_INCOME, -30);
    CHECK(test, opened_with_line());
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason.night = 5;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_FEE, 30);
    reason.night = recon_world_day("2026-10-04");
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_FEE, 30);
    reason.payee = 9;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_UNDOCUMENTED, 30);
    reason.undocumented = BOOKS_UNDOCUMENTED_SHIFT_PAY;
    reason.night = recon_world_day("2026-10-04");
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason.payee = 9;
    reason.night = 0;
    CHECK_EQ_U64(test, add(&reason), BOOKS_RECON_REJECT_BAD_FIELD);
    reason = world_reason(1, BOOKS_REASON_SALARY, 30);
    reason.payee = 9;
    CHECK_EQ_U64(test, add(&reason), WORLD_ACCEPTED);
    reason.night = recon_world_day("2026-10-04");
    CHECK_EQ_U64(test, add(&reason), WORLD_ACCEPTED);
}

static void t_a_second_note_on_a_match_is_bad(ctest_t *test) {
    books_recon_member_added other = world_reason(1, BOOKS_REASON_OTHER, 100);
    books_recon_member_added owner = world_reason(1, BOOKS_REASON_OWNER, 200);
    CHECK(test, opened_with_line());
    other.note_len = 5;
    owner.note_len = 5;
    CHECK_EQ_U64(test, add(&other), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(&owner), BOOKS_RECON_REJECT_BAD_FIELD);
    owner.note_len = 0;
    CHECK_EQ_U64(test, add(&owner), WORLD_ACCEPTED);
}

static void t_a_new_match_starts_with_money(ctest_t *test) {
    books_recon_member_added invoice = world_member(0, BOOKS_MEMBER_INVOICE, 1, 24580);
    books_recon_member_added request = world_member(0, BOOKS_MEMBER_REQUEST, 1, 5000);
    books_recon_member_added fee = world_reason(0, BOOKS_REASON_FEE, 30);
    books_recon_member_added cash = world_member(0, BOOKS_MEMBER_CASH, 1, -3250);
    CHECK(test, october());
    CHECK_EQ_U64(test, add(&invoice), BOOKS_RECON_REJECT_NO_MONEY);
    CHECK_EQ_U64(test, add(&request), BOOKS_RECON_REJECT_NO_MONEY);
    CHECK_EQ_U64(test, add(&fee), BOOKS_RECON_REJECT_NO_MONEY);
    fee.person = 0;
    CHECK_EQ_U64(test, add(&fee), BOOKS_RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, add(&cash), WORLD_ACCEPTED);
}

static void t_unknown_matches_and_subjects_are_refused(ctest_t *test) {
    books_recon_member_added member = world_member(2, BOOKS_MEMBER_INVOICE, 1, 100);
    CHECK(test, opened_with_line());
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_UNKNOWN);
    member = world_member(0, BOOKS_MEMBER_LINE, 2, -100);
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_UNKNOWN);
    member = world_member(0, BOOKS_MEMBER_CASH, 2, -100);
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_UNKNOWN);
    member = world_member(1, BOOKS_MEMBER_INVOICE, 2, 100);
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_UNKNOWN);
    member = world_member(1, BOOKS_MEMBER_REQUEST, 2, 100);
    CHECK_EQ_U64(test, add(&member), BOOKS_RECON_REJECT_UNKNOWN);
}

static void t_a_dissolved_match_takes_nothing(ctest_t *test) {
    books_recon_member_added invoice = world_member(1, BOOKS_MEMBER_INVOICE, 1, 24580);
    books_recon_member_added unknown = world_member(1, BOOKS_MEMBER_INVOICE, 5, 24580);
    CHECK(test, opened_with_line());
    CHECK_EQ_U64(test, world_dissolve(1, "Wrong line"), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(&unknown), BOOKS_RECON_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, add(&invoice), BOOKS_RECON_REJECT_DISSOLVED);
}

static void t_the_same_subject_twice_in_a_match_is_refused(ctest_t *test) {
    books_recon_member_added line = world_member(1, BOOKS_MEMBER_LINE, 1, -100);
    books_recon_member_added fee = world_reason(1, BOOKS_REASON_FEE, 30);
    books_recon_member_added salary = world_reason(1, BOOKS_REASON_SALARY, 300);
    CHECK(test, opened_with_line());
    CHECK_EQ_U64(test, add(&line), BOOKS_RECON_REJECT_TWICE);
    CHECK_EQ_U64(test, add(&fee), WORLD_ACCEPTED);
    fee.amount_cents = 40;
    CHECK_EQ_U64(test, add(&fee), BOOKS_RECON_REJECT_TWICE);
    salary.payee = 11;
    CHECK_EQ_U64(test, add(&salary), WORLD_ACCEPTED);
    salary.payee = 12;
    CHECK_EQ_U64(test, add(&salary), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(&salary), BOOKS_RECON_REJECT_TWICE);
}

CTEST_SUITE("recon_member",
    {"a_first_money_member_opens_match_one", t_a_first_money_member_opens_match_one},
    {"a_rejection_carries_what_was_received", t_a_rejection_carries_what_was_received},
    {"fields_outside_the_table_are_bad", t_fields_outside_the_table_are_bad},
    {"who_when_and_reserved_bytes_are_checked", t_who_when_and_reserved_bytes_are_checked},
    {"reason_fields_follow_the_table", t_reason_fields_follow_the_table},
    {"nights_and_payees_follow_the_table", t_nights_and_payees_follow_the_table},
    {"a_second_note_on_a_match_is_bad", t_a_second_note_on_a_match_is_bad},
    {"a_new_match_starts_with_money", t_a_new_match_starts_with_money},
    {"unknown_matches_and_subjects_are_refused", t_unknown_matches_and_subjects_are_refused},
    {"a_dissolved_match_takes_nothing", t_a_dissolved_match_takes_nothing},
    {"the_same_subject_twice_in_a_match_is_refused", t_the_same_subject_twice_in_a_match_is_refused})
