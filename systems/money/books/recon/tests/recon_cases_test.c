#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    return world_add(&member);
}

static uint8_t reason(uint32_t match, uint8_t why, int64_t amount) {
    books_recon_member_added member = world_reason(match, why, amount);
    return world_add(&member);
}

static bool balanced(uint32_t match) {
    const recon_match *record = recon_match_of(world_book(), match);
    return record != NULL && record->flags == RECON_MATCH_BALANCED && record->sum_cents == 0;
}

static bool line_matched(uint32_t line) {
    recon_line facts = world_line_facts(line);
    return recon_line_matched(world_book(), &facts);
}

static void t_one_transfer_pays_one_invoice(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -24580), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 24580, WORLD_EUR), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -24580), WORLD_ACCEPTED);
    CHECK(test, !line_matched(1));
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 24580), WORLD_ACCEPTED);
    CHECK(test, balanced(1));
    CHECK(test, line_matched(1));
    CHECK_EQ_I64(test, recon_invoice_allocated(world_book(), 1), 24580);
}

static void t_one_transfer_pays_three_invoices(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -90000), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -90000), WORLD_ACCEPTED);
    for (uint32_t invoice = 1; invoice <= 3; invoice++) {
        CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 30000, WORLD_EUR), invoice);
        CHECK(test, !balanced(1));
        CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, invoice, 30000), WORLD_ACCEPTED);
    }
    CHECK(test, balanced(1));
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->n_members, 4);
}

static void t_two_transfers_pay_one_invoice_in_parts(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-20", -40000), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-11-12", -60000), 2);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 100000, WORLD_EUR), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -40000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 40000), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_I64(test, recon_invoice_allocated(world_book(), 1), 40000);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, -60000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(2, BOOKS_MEMBER_INVOICE, 1, 60000), WORLD_ACCEPTED);
    CHECK(test, balanced(2) && line_matched(2));
    CHECK_EQ_I64(test, recon_invoice_allocated(world_book(), 1), 100000);
    CHECK_EQ_U64(test, recon_match_of(world_book(), 2)->month_day, recon_world_day("2026-11-01"));
}

static void t_a_fee_inside_the_transfer_and_a_fee_row(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -24610), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -30), 2);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 24580, WORLD_EUR), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -24610), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 24580), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_FEE, 30), WORLD_ACCEPTED);
    CHECK(test, balanced(1));
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, -30), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, BOOKS_REASON_FEE, 30), WORLD_ACCEPTED);
    CHECK(test, balanced(2) && line_matched(1) && line_matched(2));
}

static void t_a_card_settlement_of_one_night(ctest_t *test) {
    books_recon_member_added card = world_reason(1, BOOKS_REASON_CARD_INCOME, -91240);
    const recon_member *members[2];
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_WALLET, "2026-10-04", 91240), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, 91240), WORLD_ACCEPTED);
    card.night = recon_world_day("2026-10-03");
    CHECK_EQ_U64(test, world_add(&card), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_U64(test, recon_members_of(world_book(), 1, members, 2), 2);
    CHECK_EQ_I64(test, members[1]->night, recon_world_day("2026-10-03"));
}

static void t_transfers_between_own_accounts_and_payouts(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_WALLET, "2026-10-06", -50000), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-07", 50000), 2);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -50000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_LINE, 2, 50000), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1) && line_matched(2));
}

static void t_cash_deposited_and_withdrawn(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_cash("2026-10-10", LEDGER_SHARED_OUT, 100000), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-12", 100000), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-14", -20000), 2);
    CHECK_EQ_U64(test, world_cash("2026-10-14", LEDGER_SHARED_IN, 20000), 2);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, 1, -100000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_LINE, 1, 100000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, -20000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(2, BOOKS_MEMBER_CASH, 2, 20000), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && balanced(2));
    CHECK(test, recon_cash_matched(world_book(), world_reads()->ledger, 1));
    CHECK(test, recon_cash_matched(world_book(), world_reads()->ledger, 2));
}

static void t_an_invoice_paid_in_cash(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_cash("2026-10-10", LEDGER_SHARED_OUT, 3250), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 3250, WORLD_EUR), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, 1, -3250), WORLD_ACCEPTED);
    CHECK(test, !recon_cash_matched(world_book(), world_reads()->ledger, 1));
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 3250), WORLD_ACCEPTED);
    CHECK(test, recon_cash_matched(world_book(), world_reads()->ledger, 1));
}

static void t_an_invoice_paid_through_a_payment_request(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -51240), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 51240, WORLD_EUR), 1);
    CHECK_EQ_U64(test, recon_world_request(51240, MONEY_BANK_REQUESTED), 1);
    world_link(1, 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -51240), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_REQUEST, 1, 0), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 51240), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_I64(test, recon_request_allocated(world_book(), 1), 0);
}

static void t_salary_contributions_and_vat(ctest_t *test) {
    books_recon_member_added salary = world_reason(1, BOOKS_REASON_SALARY, 61200);
    const recon_member *members[2];
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-25", -61200), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-25", -24000), 2);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-26", -231000), 3);
    salary.payee = 17;
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -61200), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, world_add(&salary), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, -24000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, BOOKS_REASON_CONTRIBUTIONS, 24000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 3, -231000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(3, BOOKS_REASON_VAT, 231000), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && balanced(2) && balanced(3));
    CHECK_EQ_U64(test, recon_members_of(world_book(), 1, members, 2), 2);
    CHECK_EQ_U64(test, members[1]->payee, 17);
}

static void t_shift_pay_without_a_payroll_document(ctest_t *test) {
    books_recon_member_added pay = world_reason(1, BOOKS_REASON_UNDOCUMENTED, 8000);
    const recon_member *members[2];
    world_setup();
    CHECK_EQ_U64(test, world_cash("2026-10-17", LEDGER_SHARED_OUT, 8000), 1);
    pay.undocumented = BOOKS_UNDOCUMENTED_SHIFT_PAY;
    pay.night = recon_world_day("2026-10-17");
    pay.payee = 23;
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, 1, -8000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, world_add(&pay), WORLD_ACCEPTED);
    CHECK(test, balanced(1));
    CHECK_EQ_U64(test, recon_members_of(world_book(), 1, members, 2), 2);
    CHECK_EQ_U64(test, members[1]->payee, 23);
    CHECK_EQ_U64(test, members[1]->undocumented, BOOKS_UNDOCUMENTED_SHIFT_PAY);
    CHECK_EQ_U64(test, members[1]->decided_by, WORLD_PERSON);
}

static void t_the_owner_and_anything_else_with_a_note(ctest_t *test) {
    books_recon_member_added other = world_reason(2, BOOKS_REASON_OTHER, 1500);
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-02", 200000), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-03", -1500), 2);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, 200000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_OWNER, -200000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, -1500), WORLD_ACCEPTED);
    other.note_len = 14;
    CHECK_EQ_U64(test, world_add_note(&other, "Lost key fixed"), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && balanced(2));
    CHECK_EQ_U64(test, recon_text(world_book(), 2, BOOKS_RECON_TEXT_NOTE).len, 14);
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
