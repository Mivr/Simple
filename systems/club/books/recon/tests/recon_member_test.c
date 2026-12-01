#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/recon/tests/rcfx.h"

static rcfx_world_t g_world;

static bool october(void) {
    return rcfx_setup(&g_world) && rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -24580) == 1 &&
           rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 24580, RCFX_EUR) == 1 &&
           rcfx_cash(&g_world, "2026-10-09", LEDGER_OUT, 3250) == 1 &&
           rcfx_request(&g_world, 5000, PAYREQ_REQUESTED) == 1;
}

static uint8_t add(const recon_member_t *member) {
    return rcfx_add(&g_world, member);
}

static bool opened_with_line(void) {
    recon_member_t line = rcfx_member(0, RECON_LINE, 1, -24580);
    return october() && add(&line) == RCFX_ACCEPTED;
}

static void t_a_first_money_member_opens_match_one(ctest_t *test) {
    recon_member_t line = rcfx_member(0, RECON_LINE, 1, -24580);
    recon_member_t invoice = rcfx_member(1, RECON_INVOICE, 1, 24580);
    ev_t out[RCFX_FACTS_CAP];
    recon_member_t fact;
    CHECK(test, october());
    CHECK_EQ_U64(test, rcfx_run(&g_world, RECON_ADD_MEMBER, &line, sizeof line, out), 1);
    CHECK(test, ev_get(&out[0], &recon_types[3], &fact, sizeof fact));
    CHECK_EQ_U64(test, fact.match, 1);
    CHECK_EQ_I64(test, fact.night, rcfx_day("2026-10-05"));
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 1)->month_day, rcfx_day("2026-10-01"));
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 1)->opened_by, RCFX_PERSON);
    CHECK_EQ_U64(test, add(&invoice), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 1)->n_members, 2);
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 1)->flags, RECON_MATCH_BALANCED);
    CHECK_EQ_I64(test, recon_match(&g_world.recon, 1)->sum_cents, 0);
}

static void t_a_rejection_carries_what_was_received(ctest_t *test) {
    recon_member_t invoice = rcfx_member(7, RECON_INVOICE, 1, 100);
    ev_t out[RCFX_FACTS_CAP];
    recon_rejected_t rejected;
    CHECK(test, october());
    CHECK_EQ_U64(test, rcfx_run(&g_world, RECON_ADD_MEMBER, &invoice, sizeof invoice, out), 1);
    rejected = rcfx_rejected(&out[0]);
    CHECK_EQ_U64(test, rejected.match, 7);
    CHECK_EQ_U64(test, rejected.ref, 1);
    CHECK_EQ_U64(test, rejected.command, RECON_ADD_MEMBER);
    CHECK_EQ_U64(test, rejected.reason, RECON_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, rejected.kind, RECON_INVOICE);
    CHECK_EQ_U64(test, g_world.recon.n_rejected, 1);
}

static void t_fields_outside_the_table_are_bad(ctest_t *test) {
    recon_member_t member = rcfx_member(0, RECON_LINE, 1, -100);
    CHECK(test, october());
    member.kind = 0;
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    member.kind = 6;
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    member = rcfx_member(0, RECON_LINE, 1, -100);
    member.reason = RECON_REASON_FEE;
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    member = rcfx_member(0, RECON_LINE, 0, -100);
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    member = rcfx_member(0, RECON_LINE, 1, 0);
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    member = rcfx_member(0, RECON_LINE, 1, -100);
    member.night = rcfx_day("2026-10-05");
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    member = rcfx_member(0, RECON_LINE, 1, -100);
    member.note_len = 4;
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
}

static void t_who_when_and_reserved_bytes_are_checked(ctest_t *test) {
    recon_member_t member = rcfx_member(0, RECON_LINE, 1, -100);
    CHECK(test, october());
    member.person = 0;
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    member = rcfx_member(0, RECON_LINE, 1, -100);
    member.decided_utc = 0;
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    member = rcfx_member(0, RECON_LINE, 1, -100);
    member.reserved[31] = 1;
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    member = rcfx_member(0, RECON_LINE, 1, -10000000001);
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, g_world.recon.n_matches, 0);
}

static void t_reason_fields_follow_the_table(ctest_t *test) {
    recon_member_t reason = rcfx_reason(1, RECON_REASON_FEE, 30);
    CHECK(test, opened_with_line());
    reason.reason = 0;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason.reason = RECON_REASONS + 1;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_FEE, 30);
    reason.ref = 1;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_FEE, 0);
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_FEE, 30);
    reason.undocumented = RECON_UNDOCUMENTED_PURCHASE;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_UNDOCUMENTED, 30);
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason.undocumented = 4;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_FEE, 30);
    reason.note_len = 3;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_OTHER, 30);
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason.note_len = RECON_NOTE_MAX + 1;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
}

static void t_nights_and_payees_follow_the_table(ctest_t *test) {
    recon_member_t reason = rcfx_reason(1, RECON_REASON_CARD_INCOME, -30);
    CHECK(test, opened_with_line());
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason.night = 5;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_FEE, 30);
    reason.night = rcfx_day("2026-10-04");
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_FEE, 30);
    reason.payee = 9;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_UNDOCUMENTED, 30);
    reason.undocumented = RECON_UNDOCUMENTED_SHIFT_PAY;
    reason.night = rcfx_day("2026-10-04");
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason.payee = 9;
    reason.night = 0;
    CHECK_EQ_U64(test, add(&reason), RECON_REJECT_BAD_FIELD);
    reason = rcfx_reason(1, RECON_REASON_SALARY, 30);
    reason.payee = 9;
    CHECK_EQ_U64(test, add(&reason), RCFX_ACCEPTED);
    reason.night = rcfx_day("2026-10-04");
    CHECK_EQ_U64(test, add(&reason), RCFX_ACCEPTED);
}

static void t_a_second_note_on_a_match_is_bad(ctest_t *test) {
    recon_member_t other = rcfx_reason(1, RECON_REASON_OTHER, 100);
    recon_member_t owner = rcfx_reason(1, RECON_REASON_OWNER, 200);
    CHECK(test, opened_with_line());
    other.note_len = 5;
    owner.note_len = 5;
    CHECK_EQ_U64(test, add(&other), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(&owner), RECON_REJECT_BAD_FIELD);
    owner.note_len = 0;
    CHECK_EQ_U64(test, add(&owner), RCFX_ACCEPTED);
}

static void t_a_new_match_starts_with_money(ctest_t *test) {
    recon_member_t invoice = rcfx_member(0, RECON_INVOICE, 1, 24580);
    recon_member_t request = rcfx_member(0, RECON_REQUEST, 1, 5000);
    recon_member_t fee = rcfx_reason(0, RECON_REASON_FEE, 30);
    recon_member_t cash = rcfx_member(0, RECON_CASH, 1, -3250);
    CHECK(test, october());
    CHECK_EQ_U64(test, add(&invoice), RECON_REJECT_NO_MONEY);
    CHECK_EQ_U64(test, add(&request), RECON_REJECT_NO_MONEY);
    CHECK_EQ_U64(test, add(&fee), RECON_REJECT_NO_MONEY);
    fee.person = 0;
    CHECK_EQ_U64(test, add(&fee), RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, add(&cash), RCFX_ACCEPTED);
}

static void t_unknown_matches_and_subjects_are_refused(ctest_t *test) {
    recon_member_t member = rcfx_member(2, RECON_INVOICE, 1, 100);
    CHECK(test, opened_with_line());
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_UNKNOWN);
    member = rcfx_member(0, RECON_LINE, 2, -100);
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_UNKNOWN);
    member = rcfx_member(0, RECON_CASH, 2, -100);
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_UNKNOWN);
    member = rcfx_member(1, RECON_INVOICE, 2, 100);
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_UNKNOWN);
    member = rcfx_member(1, RECON_REQUEST, 2, 100);
    CHECK_EQ_U64(test, add(&member), RECON_REJECT_UNKNOWN);
}

static void t_a_dissolved_match_takes_nothing(ctest_t *test) {
    recon_member_t invoice = rcfx_member(1, RECON_INVOICE, 1, 24580);
    recon_member_t unknown = rcfx_member(1, RECON_INVOICE, 5, 24580);
    CHECK(test, opened_with_line());
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 1, "Wrong line"), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(&unknown), RECON_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, add(&invoice), RECON_REJECT_DISSOLVED);
}

static void t_the_same_subject_twice_in_a_match_is_refused(ctest_t *test) {
    recon_member_t line = rcfx_member(1, RECON_LINE, 1, -100);
    recon_member_t fee = rcfx_reason(1, RECON_REASON_FEE, 30);
    recon_member_t salary = rcfx_reason(1, RECON_REASON_SALARY, 300);
    CHECK(test, opened_with_line());
    CHECK_EQ_U64(test, add(&line), RECON_REJECT_TWICE);
    CHECK_EQ_U64(test, add(&fee), RCFX_ACCEPTED);
    fee.amount_cents = 40;
    CHECK_EQ_U64(test, add(&fee), RECON_REJECT_TWICE);
    salary.payee = 11;
    CHECK_EQ_U64(test, add(&salary), RCFX_ACCEPTED);
    salary.payee = 12;
    CHECK_EQ_U64(test, add(&salary), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(&salary), RECON_REJECT_TWICE);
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
