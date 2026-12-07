#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

enum { LINE_OUT = 1, LINE_LEVA = 2, LINE_DOLLAR = 3, LINE_IN = 4, LINE_VOIDED = 5 };
enum { CASH_OUT = 1, CASH_IN = 2, CASH_VOIDED = 3, CASH_CORRECTION = 4 };
enum { INVOICE = 1, CREDIT = 2, DEBIT = 3, PROFORMA = 4, ZERO = 5, UNREAD = 6, LINKED = 7 };
enum { REQUESTED = 1, PAID = 2, CANCELLED = 3 };

static bool lines(void) {
    return world_line(WORLD_MAIN, "2026-10-05", -24580) == LINE_OUT &&
           world_line(WORLD_LEVA, "2026-10-06", -48075) == LINE_LEVA &&
           world_line(WORLD_DOLLAR, "2026-10-07", -10000) == LINE_DOLLAR &&
           world_line(WORLD_MAIN, "2026-10-08", 50000) == LINE_IN &&
           world_line(WORLD_MAIN, "2026-10-09", -700) == LINE_VOIDED && world_void_line(LINE_VOIDED);
}

static void entries(void) {
    world_cash("2026-10-09", LEDGER_SHARED_OUT, 3250);
    world_cash("2026-10-10", LEDGER_SHARED_IN, 20000);
    world_cash("2026-10-11", LEDGER_SHARED_OUT, 500);
    world_void_cash(CASH_VOIDED);
    world_correction("2026-10-12", LEDGER_SHARED_OUT, 450);
}

static void documents(void) {
    uint32_t unread;
    world_invoice(INVOICES_KIND_INVOICE, 24580, WORLD_EUR);
    world_invoice(INVOICES_KIND_CREDIT_NOTE, 1500, WORLD_EUR);
    world_invoice(INVOICES_KIND_DEBIT_NOTE, 800, WORLD_EUR);
    world_invoice(INVOICES_KIND_PROFORMA, 1000, WORLD_EUR);
    world_invoice(INVOICES_KIND_INVOICE, 0, WORLD_EUR);
    unread = world_invoice(INVOICES_KIND_INVOICE, 900, WORLD_EUR);
    recon_world_invoices()->records[unread - 1u].verdict = MONEY_INVOICES_VERDICT_NONE;
    recon_world_invoices()->records[unread - 1u].reader_state = INVOICES_NEW;
    world_invoice(INVOICES_KIND_INVOICE, 12000, WORLD_EUR);
    recon_world_request(5000, MONEY_BANK_REQUESTED);
    recon_world_request(12000, MONEY_BANK_PAID);
    recon_world_request(1000, MONEY_BANK_CANCELLED);
    world_link(LINKED, PAID);
}

static bool world(void) {
    world_setup();
    if (!lines()) return false;
    entries();
    documents();
    return true;
}

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    return world_add(&member);
}

static uint8_t reason(uint32_t match, uint8_t why, int64_t amount) {
    books_recon_member_added member = world_reason(match, why, amount);
    return world_add(&member);
}

static void t_voided_and_unconvertible_money_is_not_usable(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_VOIDED, -700), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_VOIDED, 700), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_DOLLAR, -10000), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, CASH_VOIDED, -500), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, world_book()->n_matches, 0);
}

static void t_documents_must_be_read_invoices_and_live_requests(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, -100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, PROFORMA, 100), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, ZERO, 100), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, UNREAD, 100), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_REQUEST, CANCELLED, 100), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_REQUEST, PAID, 0), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_REQUEST, REQUESTED, 100), WORLD_ACCEPTED);
}

static void t_money_carries_its_own_sign(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, 100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_IN, -100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_LEVA, 100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, CASH_OUT, 100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, CASH_IN, -100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, CASH_IN, 100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, CASH_OUT, -100), WORLD_ACCEPTED);
}

static void t_documents_carry_the_sign_of_their_kind(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, -100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, INVOICE, -100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, DEBIT, -100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, CREDIT, 100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_REQUEST, REQUESTED, -100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_REQUEST, REQUESTED, 0), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_REQUEST, PAID, 100), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, INVOICE, 100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, DEBIT, 100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, CREDIT, -100), WORLD_ACCEPTED);
}

static void t_reasons_carry_the_sign_of_the_table(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, -100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_FEE, -1), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_SALARY, -1), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_CONTRIBUTIONS, -1), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_OTHER_TAX, -1), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_VAT, -1), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_OWNER, 1), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_IN, 100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, BOOKS_REASON_CARD_INCOME, 1), BOOKS_RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, reason(2, BOOKS_REASON_OWN_TRANSFER, -1), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, BOOKS_REASON_REFUND, 1), WORLD_ACCEPTED);
}

static void t_undocumented_and_card_income_signs(ctest_t *test) {
    books_recon_member_added card = world_reason(1, BOOKS_REASON_CARD_INCOME, 100);
    books_recon_member_added purchase = world_reason(1, BOOKS_REASON_UNDOCUMENTED, -100);
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_IN, 100), WORLD_ACCEPTED);
    card.night = recon_world_day("2026-10-07");
    purchase.undocumented = BOOKS_UNDOCUMENTED_PURCHASE;
    CHECK_EQ_U64(test, world_add(&card), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, world_add(&purchase), BOOKS_RECON_REJECT_SIGN);
    card.amount_cents = -100;
    CHECK_EQ_U64(test, world_add(&card), WORLD_ACCEPTED);
}

static void t_allocations_never_pass_the_amount(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, -24581), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, -24000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, -581), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, -580), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, CASH_OUT, -3251), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, INVOICE, 24581), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, CREDIT, -1501), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_REQUEST, REQUESTED, 5001), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, INVOICE, 20000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(2, BOOKS_MEMBER_INVOICE, INVOICE, 4581), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(2, BOOKS_MEMBER_INVOICE, INVOICE, 4580), WORLD_ACCEPTED);
}

static void t_the_checks_run_in_the_contract_order(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_VOIDED, 999999), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, 99999999), BOOKS_RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, -24580), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, PROFORMA, -1), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, CREDIT, 99999), BOOKS_RECON_REJECT_SIGN);
}

static void t_count_differences_go_only_with_correction_entries(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, CASH_CORRECTION, -450), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, BOOKS_REASON_COUNT_DIFFERENCE, 450), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_LINE, LINE_OUT, -10), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_CASH, CASH_OUT, -10), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK(test, recon_cash_matched(world_book(), world_reads()->ledger, CASH_CORRECTION));
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, CASH_OUT, -3250), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, BOOKS_REASON_COUNT_DIFFERENCE, 3250), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, LINE_OUT, -100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, reason(3, BOOKS_REASON_COUNT_DIFFERENCE, 100), BOOKS_RECON_REJECT_NOT_USABLE);
}

CTEST_SUITE("recon_usable",
    {"voided_and_unconvertible_money_is_not_usable", t_voided_and_unconvertible_money_is_not_usable},
    {"documents_must_be_read_invoices_and_live_requests", t_documents_must_be_read_invoices_and_live_requests},
    {"money_carries_its_own_sign", t_money_carries_its_own_sign},
    {"documents_carry_the_sign_of_their_kind", t_documents_carry_the_sign_of_their_kind},
    {"reasons_carry_the_sign_of_the_table", t_reasons_carry_the_sign_of_the_table},
    {"undocumented_and_card_income_signs", t_undocumented_and_card_income_signs},
    {"allocations_never_pass_the_amount", t_allocations_never_pass_the_amount},
    {"the_checks_run_in_the_contract_order", t_the_checks_run_in_the_contract_order},
    {"count_differences_go_only_with_correction_entries", t_count_differences_go_only_with_correction_entries})
