#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

static const char main_iban[] = "BG51EXMP96611020345678";

static const payreq_record_t *request_record(uint32_t request) {
    return payreq_get(btfx_slice(PAYREQ_SLICE), request);
}

static const invoices_record_t *invoice_record(uint32_t invoice) {
    return invoices_record(btfx_slice(INVOICES_SLICE), invoice);
}

static void t_an_unbalanced_match_is_refused_with_its_difference(ctest_t *test) {
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-03", -2000, 1), 1);
    CHECK_EQ_U64(test, btfx_invoice(1500, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Ltd", "15", NULL), 1);
    CHECK_EQ_STR(test, btfx_error("match_money", "{\"line_ids\":[1],\"invoice_ids\":[1]}"),
                 "Refused: the match does not balance: money -20.00 EUR, explained 15.00 EUR, difference -5.00 EUR. "
                 "Give amounts, add a reason, or add the missing item. Nothing changed.\n");
    CHECK_EQ_U64(test, btfx_submits(), 0);
    CHECK_EQ_STR(test, btfx_ok("match_money", "{\"line_ids\":[1],\"invoice_ids\":[1],\"amounts\":{\"line:1\":15}}"),
                 "Matched 2 items as match 1: money -15.00 EUR, explained by invoice 1.\n"
                 "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | partly matched 15.00 of 20.00 EUR (match 1)\n"
                 "Invoice 1 | Example Ltd | 15 | 15.00 EUR | now 0.00 EUR open\n"
                 "Invoice 1 is now marked paid by bank (it had no payment link).\n");
    CHECK_EQ_STR(test, btfx_ok("match_money", "{\"line_ids\":[1],\"reason\":\"fee\"}"),
                 "Matched 2 items as match 2: money -5.00 EUR, explained by reason fee.\n"
                 "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | matched (match 1, 2)\n");
}

static void t_a_partial_payment_links_the_invoice_only_when_complete(ctest_t *test) {
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-03", -20000, 1), 1);
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-20", -10000, 2), 2);
    CHECK_EQ_U64(test, btfx_invoice(30000, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Ltd", "300", main_iban), 1);
    CHECK_EQ_STR(test, btfx_ok("match_money", "{\"line_ids\":[1],\"invoice_ids\":[1],\"amounts\":{\"invoice:1\":200}}"),
                 "Matched 2 items as match 1: money -200.00 EUR, explained by invoice 1.\n"
                 "Line 1 | 2026-11-03 | bank-main | -200.00 EUR | fee | matched (match 1)\n"
                 "Invoice 1 | Example Ltd | 300 | 300.00 EUR | now 100.00 EUR open\n");
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_NONE);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("match_money", "{\"line_ids\":[2],\"invoice_ids\":[1]}"), 3),
                 "Invoice 1 is now marked paid by bank (it had no payment link).");
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_ELSEWHERE);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("dissolve_match", "{\"match_id\":1,\"why\":\"wrong line\"}"), 4), "");
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_ELSEWHERE);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("dissolve_match", "{\"match_id\":2,\"why\":\"wrong line\"}"), 3),
                 "Removed the payment link of invoice 1 (paid by bank, match 2).");
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_NONE);
}

static void t_cash_paid_invoices_are_linked_and_linked_ones_left_alone(ctest_t *test) {
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_cash("2026-11-05", 3000, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, "Shop"),
                 1);
    CHECK_EQ_U64(test, btfx_cash("2026-11-06", 4000, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, "Shop"),
                 2);
    CHECK_EQ_U64(test, btfx_cash("2026-11-06", 9900, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, "Shop"),
                 3);
    CHECK_EQ_U64(test, btfx_invoice(3000, BTFX_EUR, INVOICES_KIND_INVOICE, "Shop Ltd", "A1", NULL), 1);
    CHECK_EQ_U64(test, btfx_invoice(4000, BTFX_EUR, INVOICES_KIND_INVOICE, "Shop Ltd", "A2", NULL), 2);
    CHECK(test, btfx_link(2, INVOICES_PAID_BY_LEDGER, 3));
    CHECK_EQ_STR(test, btfx_ok("match_money", "{\"cash_ids\":[1],\"invoice_ids\":[1]}"),
                 "Matched 2 items as match 1: money -30.00 EUR, explained by invoice 1.\n"
                 "Cash 1 | night 2026-11-05 | out 30.00 EUR | supplies | Shop | matched (match 1)\n"
                 "Invoice 1 | Shop Ltd | A1 | 30.00 EUR | now 0.00 EUR open\n"
                 "Invoice 1 is now linked to cash entry 1.\n");
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_LEDGER);
    CHECK_EQ_U64(test, btfx_rows(btfx_ok("match_money", "{\"cash_ids\":[2],\"invoice_ids\":[2]}")), 3);
    CHECK_EQ_U64(test, invoice_record(2)->paid_ref, 3);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("dissolve_match", "{\"match_id\":2,\"why\":\"other entry\"}"), 3), "");
    CHECK_EQ_U64(test, invoice_record(2)->paid_ref, 3);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("dissolve_match", "{\"match_id\":1,\"why\":\"other entry\"}"), 3),
                 "Removed the payment link of invoice 1 (cash entry 1, match 1).");
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_NONE);
}

static void t_a_completed_match_marks_its_request_paid(ctest_t *test) {
    uint32_t wallet_line;
    CHECK(test, btfx_match_world());
    wallet_line = btfx_line(2, "2026-11-08", -5000, 77);
    CHECK_EQ_U64(test, wallet_line, 1);
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-09", -2500, 78), 2);
    CHECK_EQ_U64(test, btfx_request(5000, main_iban, "2026-11-01"), 1);
    CHECK_EQ_U64(test, btfx_request(2500, main_iban, "2026-11-01"), 2);
    CHECK_EQ_STR(test, btfx_ok("match_money", "{\"line_ids\":[1],\"request_ids\":[1]}"),
                 "Matched 2 items as match 1: money -50.00 EUR, explained by request 1.\n"
                 "Line 1 | 2026-11-08 | wallet-eur | -50.00 EUR | fee | matched (match 1)\n"
                 "Request 1 | 50.00 EUR | paid\n"
                 "Request 1 is now marked paid.\n");
    CHECK_EQ_U64(test, request_record(1)->paid_by, PAYREQ_PAID_BY_WALLET);
    CHECK(test, memcmp(request_record(1)->txn, bankbook_line(btfx_book(), 1)->bank_ref, CLUB_ID_BYTES) == 0);
    CHECK_EQ_U64(test, request_record(1)->paid_day, btfx_day("2026-11-08"));
    CHECK_EQ_STR(test, btfx_row(btfx_ok("match_money", "{\"line_ids\":[2],\"request_ids\":[2]}"), 3),
                 "Request 2 is now marked paid.");
    CHECK_EQ_U64(test, request_record(2)->paid_by, PAYREQ_PAID_BY_PERSON);
}

static void t_a_request_brings_its_invoices_with_amount_zero(ctest_t *test) {
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-10", -7000, 5), 1);
    CHECK_EQ_U64(test, btfx_invoice(7000, BTFX_EUR, INVOICES_KIND_INVOICE, "Sound Ltd", "S-9", main_iban), 1);
    CHECK_EQ_U64(test, btfx_request(7000, main_iban, "2026-11-02"), 1);
    CHECK(test, btfx_link(1, INVOICES_PAID_BY_REQUEST, 1));
    CHECK_EQ_STR(test, btfx_ok("match_money", "{\"line_ids\":[1],\"request_ids\":[1]}"),
                 "Matched 3 items as match 1: money -70.00 EUR, explained by invoice 1, request 1.\n"
                 "Line 1 | 2026-11-10 | bank-main | -70.00 EUR | fee | matched (match 1)\n"
                 "Invoice 1 | Sound Ltd | S-9 | 70.00 EUR | now 0.00 EUR open\n"
                 "Request 1 | 70.00 EUR | paid\n"
                 "Request 1 is now marked paid.\n");
    CHECK_EQ_U64(test, invoice_record(1)->paid_by, INVOICES_PAID_BY_REQUEST);
}

static void t_each_makes_one_match_per_money_item(ctest_t *test) {
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-03", -30, 1), 1);
    CHECK_EQ_U64(test, btfx_line(3, "2026-11-04", -88, 2), 2);
    CHECK_EQ_STR(test, btfx_ok("match_money", "{\"line_ids\":[1,2],\"reason\":\"fee\",\"each\":true}"),
                 "Made 2 matches:\n"
                 "Match 1: line 1 -0.30 EUR, reason fee\n"
                 "Match 2: line 2 -0.88 BGN (-0.45 EUR), reason fee\n"
                 "Line 1 | 2026-11-03 | bank-main | -0.30 EUR | fee | matched (match 1)\n"
                 "Line 2 | 2026-11-04 | bank-leva | -0.88 BGN (-0.45 EUR) | fee | matched (match 2)\n");
}

static void t_a_failing_sink_stops_the_match(ctest_t *test) {
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-03", -30, 1), 1);
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-04", -40, 2), 2);
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-05", -50, 3), 3);
    btfx_fail_submit(1);
    CHECK_EQ_STR(test, btfx_error("match_money", "{\"line_ids\":[1],\"reason\":\"fee\"}"),
                 "Not matched: the change could not be recorded.\n");
    btfx_fail_submit(2);
    CHECK_EQ_STR(test, btfx_error("match_money", "{\"line_ids\":[1],\"reason\":\"fee\"}"),
                 "Not matched completely: match 1 holds 1 of 2 members and does not balance; dissolve it with unmatch "
                 "and match again.\n");
    btfx_fail_submit(0);
    CHECK_EQ_STR(test, btfx_row(btfx_ok("dissolve_match", "{\"match_id\":1,\"why\":\"half\"}"), 0), "Dissolved match 1.");
    btfx_fail_submit(3);
    CHECK_EQ_STR(test, btfx_error("match_money", "{\"line_ids\":[1,2,3],\"reason\":\"fee\",\"each\":true}"),
                 "Made 1 of 3 matches; then: Not matched: the change could not be recorded.\n");
    btfx_fail_submit(0);
    btfx_forge_rejection(RECON_ADD_MEMBER, RECON_REJECT_FULL);
    CHECK_EQ_STR(test, btfx_error("match_money", "{\"line_ids\":[3],\"reason\":\"fee\"}"),
                 "Refused: the matches are full (16384 matches, 40960 items, or 255 matches on one item); nothing "
                 "changed.\n");
}

static void t_a_note_not_answered_is_a_warning(ctest_t *test) {
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_line(1, "2026-11-03", -1250, 1), 1);
    btfx_forge_silence(RECON_PUT_TEXT);
    CHECK_EQ_STR(test, btfx_ok("match_money", "{\"line_ids\":[1],\"reason\":\"other\",\"note\":\"gift card\"}"),
                 "Matched 2 items as match 1: money -12.50 EUR, explained by reason other.\n"
                 "Line 1 | 2026-11-03 | bank-main | -12.50 EUR | fee | matched (match 1)\n"
                 "Warning: the note was not recorded completely.\n");
}

static bool refusal_world(void) {
    if (!btfx_match_world()) return false;
    if (btfx_line(1, "2026-10-03", -2000, 1) != 1 || btfx_line(1, "2026-11-04", -3000, 2) != 2) return false;
    if (btfx_line(2, "2026-11-05", 1000, 3) != 3 || btfx_line(1, "2026-12-01", 2000, 4) != 4) return false;
    if (btfx_line(1, "2026-11-06", -500, 5) != 5 || btfx_settle(5, RECON_REASON_FEE) != 1) return false;
    if (btfx_line(1, "2026-11-07", -700, 6) != 6 || !btfx_void_line(6, BANKBOOK_VOID_DUPLICATE)) return false;
    if (btfx_invoice(3000, BTFX_EUR, INVOICES_KIND_PROFORMA, "Example Ltd", "P1", NULL) != 1) return false;
    if (btfx_request(3000, main_iban, "2026-11-01") != 1 || !btfx_cancel_request(1)) return false;
    return btfx_close_month("2026-10-01");
}

static const char *const k_refusals[][2] = {
    {"{\"line_ids\":[1],\"reason\":\"fee\"}", "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n"},
    {"{\"line_ids\":[5],\"reason\":\"fee\"}", "Refused: line 5 is already matched (match 1); nothing changed.\n"},
    {"{\"line_ids\":[6],\"reason\":\"fee\"}", "Refused: line 6 is voided; nothing changed.\n"},
    {"{\"line_ids\":[2],\"invoice_ids\":[1]}",
     "Refused: invoice 1 cannot take money (not read, a proforma, or no euro amount); nothing changed.\n"},
    {"{\"line_ids\":[2],\"request_ids\":[1]}", "Refused: request 1 is cancelled; nothing changed.\n"},
    {"{\"line_ids\":[2],\"reason\":\"fee\",\"amounts\":{\"line:2\":31}}",
     "Refused: line 2 has only 30.00 EUR open; nothing changed.\n"},
    {"{\"line_ids\":[3],\"reason\":\"fee\"}", "Refused: reason fee has the wrong sign for this match; nothing changed.\n"},
    {"{\"line_ids\":[4,2],\"reason\":\"owner\"}",
     "Refused: line 2 is of 2026-11, not of the match's month 2026-12 or the next; nothing changed.\n"},
    {"{\"line_ids\":[3],\"reason\":\"card_income\"}", "Refused: reason card_income needs night; nothing changed.\n"},
    {"{\"line_ids\":[2],\"reason\":\"undocumented\",\"class\":\"shift_pay\",\"night\":\"2026-11-03\"}",
     "Refused: reason undocumented needs payee; nothing changed.\n"},
    {"{\"line_ids\":[2],\"reason\":\"other\"}", "Refused: reason other needs note; nothing changed.\n"},
    {"{\"line_ids\":[2],\"cash_ids\":[],\"reason\":\"count_difference\"}",
     "Refused: reason count_difference cannot take money (voided, not read, a proforma, no euro amount, or a "
     "cancelled request); nothing changed.\n"},
};

static void t_match_refuses_before_submitting_anything(ctest_t *test) {
    size_t position;
    CHECK(test, refusal_world());
    for (position = 0; position < sizeof k_refusals / sizeof k_refusals[0]; position++) {
        CHECK_EQ_STR(test, btfx_error("match_money", k_refusals[position][0]), k_refusals[position][1]);
    }
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

CTEST_SUITE("booktool_match",
            {"an_unbalanced_match_is_refused_with_its_difference", t_an_unbalanced_match_is_refused_with_its_difference},
            {"a_partial_payment_links_the_invoice_only_when_complete",
             t_a_partial_payment_links_the_invoice_only_when_complete},
            {"cash_paid_invoices_are_linked_and_linked_ones_left_alone",
             t_cash_paid_invoices_are_linked_and_linked_ones_left_alone},
            {"a_completed_match_marks_its_request_paid", t_a_completed_match_marks_its_request_paid},
            {"a_request_brings_its_invoices_with_amount_zero", t_a_request_brings_its_invoices_with_amount_zero},
            {"each_makes_one_match_per_money_item", t_each_makes_one_match_per_money_item},
            {"a_failing_sink_stops_the_match", t_a_failing_sink_stops_the_match},
            {"a_note_not_answered_is_a_warning", t_a_note_not_answered_is_a_warning},
            {"match_refuses_before_submitting_anything", t_match_refuses_before_submitting_anything})
