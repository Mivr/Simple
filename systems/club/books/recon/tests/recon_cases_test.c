#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/recon/tests/rcfx.h"

static rcfx_world_t g_world;

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    recon_member_t member = rcfx_member(match, kind, ref, amount);
    return rcfx_add(&g_world, &member);
}

static uint8_t reason(uint32_t match, uint8_t why, int64_t amount) {
    recon_member_t member = rcfx_reason(match, why, amount);
    return rcfx_add(&g_world, &member);
}

static bool balanced(uint32_t match) {
    const recon_match_t *record = recon_match(&g_world.recon, match);
    return record != NULL && record->flags == RECON_MATCH_BALANCED && record->sum_cents == 0;
}

static bool line_matched(uint32_t line) {
    return recon_line_matched(&g_world.recon, &g_world.book, line);
}

static void t_one_transfer_pays_one_invoice(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -24580), 1);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 24580, RCFX_EUR), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -24580), RCFX_ACCEPTED);
    CHECK(test, !line_matched(1));
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 24580), RCFX_ACCEPTED);
    CHECK(test, balanced(1));
    CHECK(test, line_matched(1));
    CHECK_EQ_I64(test, recon_invoice_allocated(&g_world.recon, 1), 24580);
}

static void t_one_transfer_pays_three_invoices(ctest_t *test) {
    uint32_t invoice;
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -90000), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -90000), RCFX_ACCEPTED);
    for (invoice = 1; invoice <= 3; invoice++) {
        CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 30000, RCFX_EUR), invoice);
        CHECK(test, !balanced(1));
        CHECK_EQ_U64(test, add(1, RECON_INVOICE, invoice, 30000), RCFX_ACCEPTED);
    }
    CHECK(test, balanced(1));
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 1)->n_members, 4);
}

static void t_two_transfers_pay_one_invoice_in_parts(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-20", -40000), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-11-12", -60000), 2);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 100000, RCFX_EUR), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -40000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 40000), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_I64(test, recon_invoice_allocated(&g_world.recon, 1), 40000);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 2, -60000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(2, RECON_INVOICE, 1, 60000), RCFX_ACCEPTED);
    CHECK(test, balanced(2) && line_matched(2));
    CHECK_EQ_I64(test, recon_invoice_allocated(&g_world.recon, 1), 100000);
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 2)->month_day, rcfx_day("2026-11-01"));
}

static void t_a_fee_inside_the_transfer_and_a_fee_row(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -24610), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -30), 2);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 24580, RCFX_EUR), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -24610), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 24580), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_FEE, 30), RCFX_ACCEPTED);
    CHECK(test, balanced(1));
    CHECK_EQ_U64(test, add(0, RECON_LINE, 2, -30), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, RECON_REASON_FEE, 30), RCFX_ACCEPTED);
    CHECK(test, balanced(2) && line_matched(1) && line_matched(2));
}

static void t_a_card_settlement_of_one_night(ctest_t *test) {
    recon_member_t card = rcfx_reason(1, RECON_REASON_CARD_INCOME, -91240);
    const recon_member_rec_t *members[2];
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_WALLET, "2026-10-04", 91240), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, 91240), RCFX_ACCEPTED);
    card.night = rcfx_day("2026-10-03");
    CHECK_EQ_U64(test, rcfx_add(&g_world, &card), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_U64(test, recon_members(&g_world.recon, 1, members, 2), 2);
    CHECK_EQ_I64(test, members[1]->night, rcfx_day("2026-10-03"));
}

static void t_transfers_between_own_accounts_and_payouts(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_WALLET, "2026-10-06", -50000), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-07", 50000), 2);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -50000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_LINE, 2, 50000), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1) && line_matched(2));
}

static void t_cash_deposited_and_withdrawn(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_cash(&g_world, "2026-10-10", LEDGER_OUT, 100000), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-12", 100000), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-14", -20000), 2);
    CHECK_EQ_U64(test, rcfx_cash(&g_world, "2026-10-14", LEDGER_IN, 20000), 2);
    CHECK_EQ_U64(test, add(0, RECON_CASH, 1, -100000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_LINE, 1, 100000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 2, -20000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(2, RECON_CASH, 2, 20000), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && balanced(2));
    CHECK(test, recon_cash_matched(&g_world.recon, &g_world.ledger, 1));
    CHECK(test, recon_cash_matched(&g_world.recon, &g_world.ledger, 2));
}

static void t_an_invoice_paid_in_cash(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_cash(&g_world, "2026-10-10", LEDGER_OUT, 3250), 1);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 3250, RCFX_EUR), 1);
    CHECK_EQ_U64(test, add(0, RECON_CASH, 1, -3250), RCFX_ACCEPTED);
    CHECK(test, !recon_cash_matched(&g_world.recon, &g_world.ledger, 1));
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 3250), RCFX_ACCEPTED);
    CHECK(test, recon_cash_matched(&g_world.recon, &g_world.ledger, 1));
}

static void t_an_invoice_paid_through_a_payment_request(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -51240), 1);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 51240, RCFX_EUR), 1);
    CHECK_EQ_U64(test, rcfx_request(&g_world, 51240, PAYREQ_REQUESTED), 1);
    rcfx_link(&g_world, 1, 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -51240), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_REQUEST, 1, 0), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 51240), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_I64(test, recon_request_allocated(&g_world.recon, 1), 0);
}

static void t_salary_contributions_and_vat(ctest_t *test) {
    recon_member_t salary = rcfx_reason(1, RECON_REASON_SALARY, 61200);
    const recon_member_rec_t *members[2];
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-25", -61200), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-25", -24000), 2);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-26", -231000), 3);
    salary.payee = 17;
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -61200), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, rcfx_add(&g_world, &salary), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 2, -24000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, RECON_REASON_CONTRIBUTIONS, 24000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 3, -231000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(3, RECON_REASON_VAT, 231000), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && balanced(2) && balanced(3));
    CHECK_EQ_U64(test, recon_members(&g_world.recon, 1, members, 2), 2);
    CHECK_EQ_U64(test, members[1]->payee, 17);
}

static void t_shift_pay_without_a_payroll_document(ctest_t *test) {
    recon_member_t pay = rcfx_reason(1, RECON_REASON_UNDOCUMENTED, 8000);
    const recon_member_rec_t *members[2];
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_cash(&g_world, "2026-10-17", LEDGER_OUT, 8000), 1);
    pay.undocumented = RECON_UNDOCUMENTED_SHIFT_PAY;
    pay.night = rcfx_day("2026-10-17");
    pay.payee = 23;
    CHECK_EQ_U64(test, add(0, RECON_CASH, 1, -8000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, rcfx_add(&g_world, &pay), RCFX_ACCEPTED);
    CHECK(test, balanced(1));
    CHECK_EQ_U64(test, recon_members(&g_world.recon, 1, members, 2), 2);
    CHECK_EQ_U64(test, members[1]->payee, 23);
    CHECK_EQ_U64(test, members[1]->undocumented, RECON_UNDOCUMENTED_SHIFT_PAY);
    CHECK_EQ_U64(test, members[1]->decided_by, RCFX_PERSON);
}

static void t_the_owner_and_anything_else_with_a_note(ctest_t *test) {
    recon_member_t other = rcfx_reason(2, RECON_REASON_OTHER, 1500);
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-02", 200000), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-03", -1500), 2);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, 200000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_OWNER, -200000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 2, -1500), RCFX_ACCEPTED);
    other.note_len = 14;
    CHECK_EQ_U64(test, rcfx_add(&g_world, &other), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, rcfx_put_text(&g_world, 2, RECON_TEXT_NOTE, "Lost key fixed"), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && balanced(2));
    CHECK_EQ_U64(test, recon_text(&g_world.recon, 2, RECON_TEXT_NOTE).len, 14);
}

CTEST_SUITE("recon_cases",
    {"one_transfer_pays_one_invoice", t_one_transfer_pays_one_invoice},
    {"one_transfer_pays_three_invoices", t_one_transfer_pays_three_invoices},
    {"two_transfers_pay_one_invoice_in_parts", t_two_transfers_pay_one_invoice_in_parts},
    {"a_fee_inside_the_transfer_and_a_fee_row", t_a_fee_inside_the_transfer_and_a_fee_row},
    {"a_card_settlement_of_one_night", t_a_card_settlement_of_one_night},
    {"transfers_between_own_accounts_and_payouts", t_transfers_between_own_accounts_and_payouts},
    {"cash_deposited_and_withdrawn", t_cash_deposited_and_withdrawn},
    {"an_invoice_paid_in_cash", t_an_invoice_paid_in_cash},
    {"an_invoice_paid_through_a_payment_request", t_an_invoice_paid_through_a_payment_request},
    {"salary_contributions_and_vat", t_salary_contributions_and_vat},
    {"shift_pay_without_a_payroll_document", t_shift_pay_without_a_payroll_document},
    {"the_owner_and_anything_else_with_a_note", t_the_owner_and_anything_else_with_a_note})
