#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

static bool opened(void) {
    vlb_reading reading;
    vlb_cash_entry lemon = {.night = 0, .cents = 5000, .direction = LEDGER_SHARED_OUT, .kind = LEDGER_SHARED_KIND_EXPENSE,
                            .counterparty = "Lemon Stall"};
    vlb_cash_entry bar = {.night = 0, .cents = 4530, .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                          .counterparty = "Bar"};
    if (!vlb_reset() || !vlb_seed_people()) return false;
    vlb_set_now(vlb_local("2026-12-01", 10, 0));
    lemon.night = vlb_day("2026-11-20");
    bar.night = lemon.night;
    if (vlb_filler(1) != 1u) return false;
    reading = vlb_reading_of(1, "175032867", "2026-11-20", 4530);
    reading.method = INVOICES_METHOD_CASH;
    return vlb_read(&reading) && vlb_cash(&lemon) == 1u && vlb_cash(&bar) == 2u;
}

static invoices_answered_list linked(uint32_t entry) {
    invoices_answered_list answered = vlb_done(VIEW_LIST_TOOL_LINK, 1);
    answered.entry = entry;
    return answered;
}

static void t_a_cash_link_that_does_not_add_up_is_warned(ctest_t *test) {
    invoices_answered_list answered = linked(1);
    CHECK(test, opened() && vlb_pay(1, INVOICES_PAID_BY_LEDGER, 1, NULL));
    vlb_ok(&answered);
    CHECK_EQ_STR(test, vlb_line(0), "Linked invoice 1 to cash entry 1: paid in cash.");
    CHECK_EQ_STR(test, vlb_line(2), "Cash entry 1: out 50.00 EUR on 2026-11-20 | Lemon Stall; it pays invoices 1.");
    CHECK_EQ_STR(test, vlb_line(3), "Warning: cash entry 1 is 50.00 EUR but the invoices linked to it come to 45.30 EUR.");
    answered.result = INVOICES_RESULT_UNCHANGED;
    vlb_ok(&answered);
    CHECK(test, vlb_starts("Already linked; nothing changed.\ninvoice 1 |"));
    CHECK(test, vlb_has("| paid in cash (cash entry 1)\n"));
}

static void t_a_live_link_refuses_another(ctest_t *test) {
    invoices_answered_list marked = vlb_done(VIEW_LIST_TOOL_LINK, 1);
    invoices_answered_list again = vlb_refused(VIEW_LIST_TOOL_LINK, 1, INVOICES_REJECT_ALREADY_LINKED);
    invoices_answered_list mark = vlb_refused(VIEW_LIST_TOOL_MARK, 1, INVOICES_REJECT_LINKED);
    CHECK(test, opened() && vlb_pay(1, INVOICES_PAID_ELSEWHERE, 0, "owner's card"));
    vlb_ok(&marked);
    CHECK(test, vlb_starts("Marked invoice 1 as paid elsewhere.\ninvoice 1 | 2026-11-20 | Supplier 1 | EIK 175032867 | no N1 | "
                           "45.30 EUR | due 2026-12-04 (none printed) | cash | IBAN none | paid elsewhere: owner's card\n"));
    CHECK_EQ_STR(test, vlb_error(&again),
                 "Refused: invoice 1 is already paid elsewhere: owner's card; unlink it first with unlink_invoice_payment. "
                 "Nothing changed.\n");
    CHECK_EQ_STR(test, vlb_error(&mark),
                 "Refused: invoice 1 has a payment link (paid elsewhere: owner's card); unlink it first. Nothing changed.\n");
}

static void t_unlinking_names_what_the_link_was(ctest_t *test) {
    invoices_answered_list unlinked = vlb_done(VIEW_LIST_TOOL_UNLINK, 1);
    invoices_answered_list none = vlb_refused(VIEW_LIST_TOOL_UNLINK, 1, INVOICES_REJECT_NOT_LINKED);
    unlinked.pay_before = INVOICES_PAY_PAID;
    CHECK(test, opened() && vlb_pay(1, INVOICES_PAID_ELSEWHERE, 0, "owner's card") && vlb_pay(1, INVOICES_PAID_BY_NONE, 0, NULL));
    vlb_ok(&unlinked);
    CHECK(test, vlb_starts("Unlinked invoice 1; it was paid elsewhere: owner's card.\ninvoice 1 |"));
    CHECK_EQ_STR(test, vlb_error(&none), "Refused: invoice 1 has no payment link; nothing changed.\n");
}

static void t_unpayable_invoices_and_unusable_entries_are_refused(ctest_t *test) {
    invoices_answered_list entry = vlb_refused(VIEW_LIST_TOOL_LINK, 1, INVOICES_REJECT_UNUSABLE);
    invoices_answered_list waiting = vlb_refused(VIEW_LIST_TOOL_LINK, 2, INVOICES_REJECT_NOT_PAYABLE);
    invoices_answered_list credit = vlb_refused(VIEW_LIST_TOOL_LINK, 1, INVOICES_REJECT_NOT_PAYABLE);
    vlb_correction note = {.invoice = 1, .fields = 1u << 14, .kind = INVOICES_KIND_CREDIT_NOTE};
    entry.entry = 2;
    CHECK(test, opened());
    CHECK_EQ_STR(test, vlb_error(&entry), "Refused: cash entry 2 is voided or is not cash taken out; nothing changed.\n");
    CHECK(test, vlb_filler(2) == 2);
    CHECK_EQ_STR(test, vlb_error(&waiting),
                 "Refused: invoice 2 is not a read invoice that can be paid (waiting to be read); nothing changed.\n");
    CHECK(test, vlb_correct(&note));
    CHECK_EQ_STR(test, vlb_error(&credit),
                 "Refused: invoice 1 is not a read invoice that can be paid (a credit note); nothing changed.\n");
}

static void t_a_standing_request_cannot_be_unlinked_but_a_cancelled_one_can(ctest_t *test) {
    invoices_answered_list standing = vlb_refused(VIEW_LIST_TOOL_UNLINK, 1, INVOICES_REJECT_REQUEST_ACTIVE);
    invoices_answered_list unlinked = vlb_done(VIEW_LIST_TOOL_UNLINK, 1);
    CHECK(test, opened() && vlb_request(MONEY_BANK_REQUESTED) == 1u && vlb_pay(1, INVOICES_PAID_BY_REQUEST, 1, NULL));
    CHECK_EQ_STR(test, vlb_error(&standing),
                 "Refused: invoice 1 is in payment request 1, which is requested; cancel the request in the bank tools first. "
                 "Nothing changed.\n");
    CHECK(test, vlb_set_request(1, MONEY_BANK_CANCELLED) && vlb_pay(1, INVOICES_PAID_BY_NONE, 0, NULL));
    unlinked.pay_before = INVOICES_PAY_UNPAID;
    unlinked.request = 1u;
    vlb_ok(&unlinked);
    CHECK(test, vlb_starts("Unlinked invoice 1; it was unpaid; request 1 was cancelled.\n"));
}

static void t_a_mark_is_refused_once_marked(ctest_t *test) {
    invoices_answered_list done = vlb_done(VIEW_LIST_TOOL_MARK, 1);
    invoices_answered_list again = vlb_refused(VIEW_LIST_TOOL_MARK, 1, INVOICES_REJECT_ALREADY_MARKED);
    CHECK(test, opened() && vlb_mark(1, VLB_BORIS, "dup"));
    vlb_ok(&done);
    CHECK(test, vlb_starts("Marked invoice 1 as not an invoice.\ninvoice 1 | found 2026-12-01 10:00 | not an invoice, marked by "
                           "Boris Kolev 2026-12-01 10:00: dup | pdf |"));
    CHECK_EQ_STR(test, vlb_error(&again),
                 "Refused: invoice 1 is already marked not an invoice (by Boris Kolev 2026-12-01 10:00: dup); nothing changed.\n");
}

static void t_link_and_mark_failures_have_their_texts(ctest_t *test) {
    invoices_answered_list full = vlb_refused(VIEW_LIST_TOOL_LINK, 1, INVOICES_REJECT_TEXTS_FULL);
    invoices_answered_list unknown = vlb_refused(VIEW_LIST_TOOL_LINK, 1, INVOICES_REJECT_UNKNOWN);
    invoices_answered_list unlink = vlb_refused(VIEW_LIST_TOOL_UNLINK, 1, INVOICES_REJECT_UNKNOWN);
    invoices_answered_list mark = vlb_refused(VIEW_LIST_TOOL_MARK, 1, INVOICES_REJECT_BAD_FIELD);
    CHECK(test, opened());
    CHECK_EQ_STR(test, vlb_error(&full), "Refused: the invoice text space is full; nothing changed.\n");
    CHECK_EQ_STR(test, vlb_error(&unknown), "Refused: the link is not valid (reason 4); nothing changed.\n");
    CHECK_EQ_STR(test, vlb_error(&unlink), "Refused: the link is not valid (reason 4); nothing changed.\n");
    CHECK_EQ_STR(test, vlb_error(&mark), "Refused: the mark is not valid (reason 1); nothing changed.\n");
}

static void t_a_note_that_was_not_recorded_completely_is_named(ctest_t *test) {
    invoices_answered_list done = vlb_done(VIEW_LIST_TOOL_MARK, 1);
    invoices_answered_list link = linked(0);
    CHECK(test, opened() && vlb_mark(1, VLB_BORIS, "x"));
    vlb_record(1)->text_missing |= MONEY_INVOICES_MISSING_PERSON_NOTE;
    vlb_record(1)->text[MONEY_INVOICES_SLOT_PERSON_NOTE].length = 0;
    done.flags = INVOICES_LIST_TEXT_INCOMPLETE;
    link.flags = INVOICES_LIST_TEXT_INCOMPLETE;
    vlb_ok(&done);
    CHECK(test, vlb_has(": (incomplete) | pdf |"));
    CHECK(test, vlb_has("Warning: the reason was not recorded completely.\n"));
    vlb_ok(&link);
    CHECK(test, vlb_has("Warning: the note was not recorded completely.\n"));
}

CTEST_SUITE("view_list_link",
            {"a_cash_link_that_does_not_add_up_is_warned", t_a_cash_link_that_does_not_add_up_is_warned},
            {"a_live_link_refuses_another", t_a_live_link_refuses_another},
            {"unlinking_names_what_the_link_was", t_unlinking_names_what_the_link_was},
            {"unpayable_invoices_and_unusable_entries_are_refused", t_unpayable_invoices_and_unusable_entries_are_refused},
            {"a_standing_request_cannot_be_unlinked_but_a_cancelled_one_can",
             t_a_standing_request_cannot_be_unlinked_but_a_cancelled_one_can},
            {"a_mark_is_refused_once_marked", t_a_mark_is_refused_once_marked},
            {"link_and_mark_failures_have_their_texts", t_link_and_mark_failures_have_their_texts},
            {"a_note_that_was_not_recorded_completely_is_named", t_a_note_that_was_not_recorded_completely_is_named})
