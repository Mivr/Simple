#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

static bool opened(void) {
    return itfx_open(itfx_local("2026-12-01", 10, 0)) &&
           itfx_invoice(1, "175032867", "2026-11-20", "45.30", "\"payment_method\":\"cash\"") == 1 &&
           itfx_cash(itfx_day("2026-11-20"), 5000, LEDGER_OUT, LEDGER_KIND_EXPENSE, "Lemon Stall") == 1 &&
           itfx_cash(itfx_day("2026-11-20"), 4530, LEDGER_IN, LEDGER_KIND_INCOME, "Bar") == 2;
}

static void t_a_cash_link_that_does_not_add_up_is_warned(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    text = itfx_ok("link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":1}");
    CHECK_EQ_STR(test, itfx_line(text, 2), "Cash entry 1: out 50.00 EUR on 2026-11-20 | Lemon Stall; it pays invoices "
                                           "1.");
    CHECK_EQ_STR(test, itfx_line(text, 3),
                 "Warning: cash entry 1 is 50.00 EUR but the invoices linked to it come to 45.30 EUR.");
    text = itfx_ok("link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":1}");
    CHECK(test, itfx_starts(text, "Already linked; nothing changed.\ninvoice 1 |"));
    CHECK(test, strstr(text, "| paid in cash (cash entry 1)\n") != NULL);
}

static void t_a_live_link_refuses_another(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, itfx_starts(itfx_ok("link_invoice_payment", "{\"invoice_id\":1,\"paid_elsewhere\":\"owner's card\"}"),
                         "Marked invoice 1 as paid elsewhere.\ninvoice 1 | 2026-11-20 | Supplier 1 | EIK 175032867 | "
                         "no N1 | 45.30 EUR | due 2026-12-04 (none printed) | cash | IBAN none | paid elsewhere: "
                         "owner's card\n"));
    CHECK_EQ_STR(test, itfx_error("link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":1}"),
                 "Refused: invoice 1 is already paid elsewhere: owner's card; unlink it first with "
                 "unlink_invoice_payment. Nothing changed.\n");
    CHECK_EQ_STR(test, itfx_error("mark_not_an_invoice", "{\"invoice_id\":1,\"reason\":\"dup\"}"),
                 "Refused: invoice 1 has a payment link (paid elsewhere: owner's card); unlink it first. Nothing "
                 "changed.\n");
    CHECK(test, itfx_starts(itfx_ok("unlink_invoice_payment", "{\"invoice_id\":1}"),
                         "Unlinked invoice 1; it was paid elsewhere: owner's card.\ninvoice 1 |"));
    CHECK_EQ_STR(test, itfx_error("unlink_invoice_payment", "{\"invoice_id\":1}"),
                 "Refused: invoice 1 has no payment link; nothing changed.\n");
}

static void t_unpayable_invoices_and_unusable_entries_are_refused(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, itfx_error("link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":2}"),
                 "Refused: cash entry 2 is voided or is not cash taken out; nothing changed.\n");
    CHECK(test, itfx_filler(2) == 2);
    CHECK_EQ_STR(test, itfx_error("link_invoice_payment", "{\"invoice_id\":2,\"cash_entry_id\":1}"),
                 "Refused: invoice 2 is not a read invoice that can be paid (waiting to be read); nothing changed.\n");
    CHECK(test,
          itfx_starts(itfx_ok("correct_invoice", "{\"invoice_id\":1,\"document_kind\":\"credit_note\"}"), "Corr"));
    CHECK_EQ_STR(test, itfx_error("link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":1}"),
                 "Refused: invoice 1 is not a read invoice that can be paid (a credit note); nothing changed.\n");
}

static void t_a_standing_request_cannot_be_unlinked_but_a_cancelled_one_can(ctest_t *test) {
    uint32_t request;
    CHECK(test, opened());
    request = itfx_request(4530, itfx_day("2026-12-10"));
    CHECK(test, itfx_link(1, INVOICES_PAID_BY_REQUEST, request));
    CHECK_EQ_STR(test, itfx_error("unlink_invoice_payment", "{\"invoice_id\":1}"),
                 "Refused: invoice 1 is in payment request 1, which is requested; cancel the request in the bank tools "
                 "first. Nothing changed.\n");
    CHECK(test, itfx_cancel_request(request));
    CHECK(test, itfx_starts(itfx_ok("unlink_invoice_payment", "{\"invoice_id\":1}"),
                         "Unlinked invoice 1; it was unpaid; request 1 was cancelled.\n"));
}

static void t_a_mark_is_refused_once_marked(ctest_t *test) {
    CHECK(test, opened());
    itfx_set_caller(ITFX_BORIS);
    CHECK(test, itfx_starts(itfx_ok("mark_not_an_invoice", "{\"invoice_id\":1,\"reason\":\"dup\"}"),
                         "Marked invoice 1 as not an invoice.\ninvoice 1 | found 2026-12-01 10:00 | not an invoice, "
                         "marked by Boris Kolev 2026-12-01 10:00: dup | pdf |"));
    CHECK_EQ_STR(test, itfx_error("mark_not_an_invoice", "{\"invoice_id\":1,\"reason\":\"again\"}"),
                 "Refused: invoice 1 is already marked not an invoice (by Boris Kolev 2026-12-01 10:00: dup); nothing "
                 "changed.\n");
}

static void t_link_and_mark_failures_have_their_texts(ctest_t *test) {
    CHECK(test, opened());
    itfx_forge_rejection(INVOICES_SET_PAYMENT, INVOICES_REJECT_TEXTS_FULL);
    CHECK_EQ_STR(test, itfx_error("link_invoice_payment", "{\"invoice_id\":1,\"paid_elsewhere\":\"x\"}"),
                 "Refused: the invoice text space is full; nothing changed.\n");
    itfx_forge_rejection(INVOICES_SET_PAYMENT, INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_STR(test, itfx_error("link_invoice_payment", "{\"invoice_id\":1,\"paid_elsewhere\":\"x\"}"),
                 "Refused: the link is not valid (reason 4); nothing changed.\n");
    CHECK_EQ_STR(test, itfx_error("unlink_invoice_payment", "{\"invoice_id\":1}"),
                 "Refused: the link is not valid (reason 4); nothing changed.\n");
    itfx_forge_rejection(INVOICES_MARK, INVOICES_REJECT_BAD_FIELD);
    CHECK_EQ_STR(test, itfx_error("mark_not_an_invoice", "{\"invoice_id\":1,\"reason\":\"x\"}"),
                 "Refused: the mark is not valid (reason 1); nothing changed.\n");
    itfx_forge_rejection(0, 0);
    itfx_fail_submit(1);
    CHECK_EQ_STR(test, itfx_error("mark_not_an_invoice", "{\"invoice_id\":1,\"reason\":\"x\"}"),
                 "Not recorded: the change could not be recorded.\n");
    itfx_fail_submit(1);
    CHECK_EQ_STR(test, itfx_error("link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":1}"),
                 "Not recorded: the change could not be recorded.\n");
    itfx_refuse_part(1, INVOICES_REJECT_TEXT_ORDER);
    CHECK(test, strstr(itfx_ok("mark_not_an_invoice", "{\"invoice_id\":1,\"reason\":\"x\"}"),
                    ": (incomplete) | pdf |") != NULL);
}

CTEST_SUITE("invtool_link",
            {"a_cash_link_that_does_not_add_up_is_warned", t_a_cash_link_that_does_not_add_up_is_warned},
            {"a_live_link_refuses_another", t_a_live_link_refuses_another},
            {"unpayable_invoices_and_unusable_entries_are_refused",
             t_unpayable_invoices_and_unusable_entries_are_refused},
            {"a_standing_request_cannot_be_unlinked_but_a_cancelled_one_can",
             t_a_standing_request_cannot_be_unlinked_but_a_cancelled_one_can},
            {"a_mark_is_refused_once_marked", t_a_mark_is_refused_once_marked},
            {"link_and_mark_failures_have_their_texts", t_link_and_mark_failures_have_their_texts})
