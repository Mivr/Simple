#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

static const char main_iban[] = "BG51EXMP96611020345678";

static const money_invoices_record *invoice_record(uint32_t invoice) {
    return money_invoices_record_of(scene_invoices(), invoice);
}

static bool line_invoice_world(void) {
    if (!scene_open() || !scene_match_world()) return false;
    if (scene_line(1, "2026-11-03", -2000, SCENE_KIND_FEE) != 1) return false;
    return scene_invoice(1500, INVOICES_KIND_INVOICE, "15", NULL) == 1;
}

static void t_an_unbalanced_match_is_refused_with_its_difference(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_member(BOOKS_MEMBER_INVOICE, 1)};
    scene_why none = scene_reason(0), fee = scene_reason(BOOKS_REASON_FEE);
    const books_answered *answered;
    invoices_set_payment payment;
    char note[64] = {0};
    CHECK(test, line_invoice_world());
    answered = direct_match(members, 2, &none);
    CHECK_EQ_U64(test, answered->outcome, BOOKS_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answered->refusal, PLANNER_FAIL_UNBALANCED);
    CHECK_EQ_I64(test, answered->money_cents, -2000);
    CHECK_EQ_I64(test, answered->explained_cents, 1500);
    CHECK_EQ_U64(test, direct_sound() ? direct_total() : 0u, 1);
    members[0] = scene_given(BOOKS_MEMBER_LINE, 1, 1500);
    answered = direct_match(members, 2, &none);
    CHECK_EQ_U64(test, direct_sound() ? answered->match : 0u, 1);
    CHECK_EQ_I64(test, answered->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 2);
    CHECK_EQ_U64(test, direct_note_of(1), PLANNER_NOTE_BANK);
    CHECK(test, direct_find(INVOICES_SET_PAYMENT, 0, note, sizeof payment + 30));
    memcpy(&payment, note, sizeof payment);
    CHECK_EQ_U64(test, payment.paid_by, INVOICES_PAID_ELSEWHERE);
    CHECK_EQ_STR(test, note + sizeof payment, "bank bank-main line 1, match 1");
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_ELSEWHERE);
    members[0] = scene_member(BOOKS_MEMBER_LINE, 1);
    answered = direct_match(members, 1, &fee);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, answered->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_I64(test, answered->match, 2);
    CHECK_EQ_I64(test, recon_line_allocated(scene_matches(), 1), -2000);
}

static bool partial_world(void) {
    if (!scene_open() || !scene_match_world()) return false;
    if (scene_line(1, "2026-11-03", -20000, SCENE_KIND_FEE) != 1) return false;
    if (scene_line(1, "2026-11-20", -10000, SCENE_KIND_FEE) != 2) return false;
    return scene_invoice(30000, INVOICES_KIND_INVOICE, "300", main_iban) == 1;
}

static void t_a_partial_payment_links_the_invoice_only_when_complete(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_given(BOOKS_MEMBER_INVOICE, 1, 20000)};
    scene_why none = scene_reason(0);
    CHECK(test, partial_world());
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_count(INVOICES_SET_PAYMENT), 0);
    CHECK_EQ_U64(test, direct_note_of(1), PLANNER_NOTE_NONE);
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_NONE);
    members[0] = scene_member(BOOKS_MEMBER_LINE, 2);
    members[1] = scene_member(BOOKS_MEMBER_INVOICE, 1);
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->match, 2);
    CHECK_EQ_U64(test, direct_note_of(1), PLANNER_NOTE_BANK);
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_ELSEWHERE);
    CHECK_EQ_U64(test, direct_unmatch(1, "wrong line")->outcome, BOOKS_OUTCOME_DONE);
    CHECK(test, direct_sound() && direct_count(INVOICES_SET_PAYMENT) == 0);
    CHECK_EQ_U64(test, direct_note_of(1), PLANNER_NOTE_NONE);
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_ELSEWHERE);
    CHECK_EQ_U64(test, direct_unmatch(2, "wrong line")->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_note_of(1), PLANNER_NOTE_REMOVED);
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_NONE);
}

static bool cash_world(void) {
    uint8_t expense = LEDGER_SHARED_KIND_EXPENSE, supplies = LEDGER_SHARED_CATEGORY_SUPPLIES;
    if (!scene_open() || !scene_match_world()) return false;
    if (scene_cash("2026-11-05", -3000, expense, supplies) != 1) return false;
    if (scene_cash("2026-11-06", -4000, expense, supplies) != 2) return false;
    if (scene_cash("2026-11-06", -9900, expense, supplies) != 3) return false;
    if (scene_invoice(3000, INVOICES_KIND_INVOICE, "A1", NULL) != 1) return false;
    if (scene_invoice(4000, INVOICES_KIND_INVOICE, "A2", NULL) != 2) return false;
    return scene_link(2, INVOICES_PAID_BY_LEDGER, 3);
}

static void t_cash_paid_invoices_are_linked_and_linked_ones_left_alone(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_CASH, 1), scene_member(BOOKS_MEMBER_INVOICE, 1)};
    scene_why none = scene_reason(0);
    invoices_set_payment payment;
    CHECK(test, cash_world());
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->match, 1);
    CHECK_EQ_U64(test, direct_note_of(1), PLANNER_NOTE_CASH);
    CHECK(test, direct_find(INVOICES_SET_PAYMENT, 0, &payment, sizeof payment));
    CHECK(test, payment.paid_by == INVOICES_PAID_BY_LEDGER && payment.reference == 1 && payment.note_len == 0);
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_LEDGER);
    members[0] = scene_member(BOOKS_MEMBER_CASH, 2);
    members[1] = scene_member(BOOKS_MEMBER_INVOICE, 2);
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->match, 2);
    CHECK(test, direct_count(INVOICES_SET_PAYMENT) == 0 && direct_note_of(1) == PLANNER_NOTE_NONE);
    CHECK_EQ_U64(test, invoice_record(2)->paid_ref, 3);
    CHECK_EQ_U64(test, direct_unmatch(2, "other entry")->outcome, BOOKS_OUTCOME_DONE);
    CHECK(test, direct_count(INVOICES_SET_PAYMENT) == 0 && direct_note_of(1) == PLANNER_NOTE_NONE);
    CHECK_EQ_U64(test, invoice_record(2)->paid_ref, 3);
    CHECK_EQ_U64(test, direct_unmatch(1, "other entry")->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_note_of(1), PLANNER_NOTE_CASH);
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_NONE);
}

static bool request_world(void) {
    if (!scene_open() || !scene_match_world()) return false;
    if (scene_line(2, "2026-11-08", -5000, SCENE_KIND_TRANSFER_OUT) != 1) return false;
    if (scene_line(1, "2026-11-09", -2500, SCENE_KIND_TRANSFER_OUT) != 2) return false;
    return scene_request(5000, main_iban, "2026-11-01") == 1 && scene_request(2500, main_iban, "2026-11-01") == 2;
}

static void t_a_completed_match_marks_its_request_paid(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_member(BOOKS_MEMBER_REQUEST, 1)};
    scene_why none = scene_reason(0);
    bank_payreq_payment_marked marked;
    CHECK(test, request_world());
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->match, 1);
    CHECK_EQ_U64(test, direct_note_of(1), PLANNER_NOTE_PAID);
    CHECK(test, direct_sound() && direct_find(BANK_PAYREQ_PAYMENT_MARKED, 0, &marked, sizeof marked));
    CHECK_EQ_U64(test, marked.paid_by, BANK_PAID_BY_WALLET);
    CHECK(test, memcmp(marked.txn, bankbook_line_of(scene_book(), 1)->bank_ref, BANK_ID_BYTES) == 0);
    CHECK_EQ_I64(test, marked.paid_day, scene_day("2026-11-08"));
    CHECK_EQ_U64(test, marked.marked_by, SCENE_PERSON);
    CHECK_EQ_U64(test, money_bank_request_of(scene_bank(), 1)->status, MONEY_BANK_PAID);
    members[0] = scene_member(BOOKS_MEMBER_LINE, 2);
    members[1] = scene_member(BOOKS_MEMBER_REQUEST, 2);
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->match, 2);
    CHECK(test, direct_note_of(1) == PLANNER_NOTE_PAID && direct_find(BANK_PAYREQ_PAYMENT_MARKED, 0, &marked, sizeof marked));
    CHECK_EQ_U64(test, marked.paid_by, BANK_PAID_BY_PERSON);
}

static void t_a_request_brings_its_invoices_with_amount_zero(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_member(BOOKS_MEMBER_INVOICE, 1),
                                    scene_member(BOOKS_MEMBER_REQUEST, 1)};
    scene_why none = scene_reason(0);
    books_recon_member_added added;
    CHECK_EQ_U64(test, scene_open(), true);
    CHECK_EQ_U64(test, scene_match_world(), true);
    CHECK_EQ_U64(test, scene_line(1, "2026-11-10", -7000, SCENE_KIND_TRANSFER_OUT), 1);
    CHECK_EQ_U64(test, scene_invoice(7000, INVOICES_KIND_INVOICE, "S-9", main_iban), 1);
    CHECK_EQ_U64(test, scene_request(7000, main_iban, "2026-11-02"), 1);
    CHECK(test, scene_link(1, INVOICES_PAID_BY_REQUEST, 1));
    CHECK_EQ_U64(test, direct_match(members, 3, &none)->count, 3);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, direct_answer()->match, 1);
    CHECK(test, direct_find(BOOKS_RECON_MEMBER_ADDED, 2, &added, sizeof added));
    CHECK_EQ_I64(test, added.kind, BOOKS_MEMBER_REQUEST);
    CHECK_EQ_I64(test, added.amount_cents, 0);
    CHECK_EQ_I64(test, direct_note_of(1), PLANNER_NOTE_NONE);
    CHECK_EQ_I64(test, direct_note_of(2), PLANNER_NOTE_PAID);
    CHECK_EQ_U64(test, direct_count(INVOICES_SET_PAYMENT), 0);
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_REQUEST);
}

static void t_each_makes_one_match_per_money_item(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_member(BOOKS_MEMBER_LINE, 2)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    const books_answered *answered;
    books_recon_member_added added;
    fee.each = 1;
    CHECK_EQ_U64(test, scene_open(), true);
    CHECK_EQ_U64(test, scene_match_world(), true);
    CHECK_EQ_U64(test, scene_line(1, "2026-11-03", -30, SCENE_KIND_FEE), 1);
    CHECK_EQ_U64(test, scene_line(3, "2026-11-04", -88, SCENE_KIND_FEE), 2);
    answered = direct_match(members, 2, &fee);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, answered->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_I64(test, answered->status, 1);
    CHECK_EQ_I64(test, answered->added, 1);
    CHECK_EQ_I64(test, answered->count, 2);
    CHECK_EQ_I64(test, answered->offset, 2);
    CHECK_EQ_U64(test, answered->match, 1);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 4);
    CHECK(test, direct_find(BOOKS_RECON_MEMBER_ADDED, 3, &added, sizeof added));
    CHECK_EQ_I64(test, added.match, 2);
    CHECK_EQ_I64(test, added.kind, BOOKS_MEMBER_REASON);
    CHECK_EQ_I64(test, added.amount_cents, 45);
    CHECK_EQ_U64(test, scene_matches()->n_matches, 2);
}

CTEST_SUITE("planner_match",
            {"an_unbalanced_match_is_refused_with_its_difference", t_an_unbalanced_match_is_refused_with_its_difference},
            {"a_partial_payment_links_the_invoice_only_when_complete",
             t_a_partial_payment_links_the_invoice_only_when_complete},
            {"cash_paid_invoices_are_linked_and_linked_ones_left_alone",
             t_cash_paid_invoices_are_linked_and_linked_ones_left_alone},
            {"a_completed_match_marks_its_request_paid", t_a_completed_match_marks_its_request_paid},
            {"a_request_brings_its_invoices_with_amount_zero", t_a_request_brings_its_invoices_with_amount_zero},
            {"each_makes_one_match_per_money_item", t_each_makes_one_match_per_money_item})
