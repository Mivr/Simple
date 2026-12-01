#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/recon/tests/rcfx.h"

enum { LINE_OUT = 1, LINE_LEVA = 2, LINE_DOLLAR = 3, LINE_IN = 4, LINE_VOIDED = 5 };
enum { CASH_OUT = 1, CASH_IN = 2, CASH_VOIDED = 3, CASH_CORRECTION = 4 };
enum { INVOICE = 1, CREDIT = 2, DEBIT = 3, PROFORMA = 4, ZERO = 5, UNREAD = 6, LINKED = 7 };
enum { REQUESTED = 1, PAID = 2, CANCELLED = 3 };

static rcfx_world_t g_world;

static bool lines(void) {
    return rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -24580) == LINE_OUT &&
           rcfx_line(&g_world, RCFX_LEVA, "2026-10-06", -48075) == LINE_LEVA &&
           rcfx_line(&g_world, RCFX_DOLLAR, "2026-10-07", -10000) == LINE_DOLLAR &&
           rcfx_line(&g_world, RCFX_MAIN, "2026-10-08", 50000) == LINE_IN &&
           rcfx_line(&g_world, RCFX_MAIN, "2026-10-09", -700) == LINE_VOIDED && rcfx_void_line(&g_world, LINE_VOIDED);
}

static void entries(void) {
    rcfx_cash(&g_world, "2026-10-09", LEDGER_OUT, 3250);
    rcfx_cash(&g_world, "2026-10-10", LEDGER_IN, 20000);
    rcfx_cash(&g_world, "2026-10-11", LEDGER_OUT, 500);
    rcfx_void_cash(&g_world, CASH_VOIDED);
    rcfx_correction(&g_world, "2026-10-12", LEDGER_OUT, 450);
}

static void documents(void) {
    uint32_t unread;
    rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 24580, RCFX_EUR);
    rcfx_invoice(&g_world, INVOICES_KIND_CREDIT_NOTE, 1500, RCFX_EUR);
    rcfx_invoice(&g_world, INVOICES_KIND_DEBIT_NOTE, 800, RCFX_EUR);
    rcfx_invoice(&g_world, INVOICES_KIND_PROFORMA, 1000, RCFX_EUR);
    rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 0, RCFX_EUR);
    unread = rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 900, RCFX_EUR);
    g_world.invoices.records[unread - 1u].verdict = INVOICES_VERDICT_NONE;
    g_world.invoices.records[unread - 1u].reader_state = INVOICES_NEW;
    rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 12000, RCFX_EUR);
    rcfx_request(&g_world, 5000, PAYREQ_REQUESTED);
    rcfx_request(&g_world, 12000, PAYREQ_PAID);
    rcfx_request(&g_world, 1000, PAYREQ_CANCELLED);
    rcfx_link(&g_world, LINKED, PAID);
}

static bool world(void) {
    if (!rcfx_setup(&g_world) || !lines()) return false;
    entries();
    documents();
    return true;
}

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    recon_member_t member = rcfx_member(match, kind, ref, amount);
    return rcfx_add(&g_world, &member);
}

static uint8_t reason(uint32_t match, uint8_t why, int64_t amount) {
    recon_member_t member = rcfx_reason(match, why, amount);
    return rcfx_add(&g_world, &member);
}

static void t_voided_and_unconvertible_money_is_not_usable(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_VOIDED, -700), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_VOIDED, 700), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_DOLLAR, -10000), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, RECON_CASH, CASH_VOIDED, -500), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, g_world.recon.n_matches, 0);
}

static void t_documents_must_be_read_invoices_and_live_requests(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, -100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, PROFORMA, 100), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, ZERO, 100), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, UNREAD, 100), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, RECON_REQUEST, CANCELLED, 100), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, RECON_REQUEST, PAID, 0), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_REQUEST, REQUESTED, 100), RCFX_ACCEPTED);
}

static void t_money_carries_its_own_sign(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, 100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_IN, -100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_LEVA, 100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, RECON_CASH, CASH_OUT, 100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, RECON_CASH, CASH_IN, -100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, RECON_CASH, CASH_IN, 100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_CASH, CASH_OUT, -100), RCFX_ACCEPTED);
}

static void t_documents_carry_the_sign_of_their_kind(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, -100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, INVOICE, -100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, DEBIT, -100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, CREDIT, 100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, RECON_REQUEST, REQUESTED, -100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, RECON_REQUEST, REQUESTED, 0), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, RECON_REQUEST, PAID, 100), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, INVOICE, 100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, DEBIT, 100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, CREDIT, -100), RCFX_ACCEPTED);
}

static void t_reasons_carry_the_sign_of_the_table(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, -100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_FEE, -1), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_SALARY, -1), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_CONTRIBUTIONS, -1), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_OTHER_TAX, -1), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_VAT, -1), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_OWNER, 1), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_IN, 100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, RECON_REASON_CARD_INCOME, 1), RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, reason(2, RECON_REASON_OWN_TRANSFER, -1), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, RECON_REASON_REFUND, 1), RCFX_ACCEPTED);
}

static void t_undocumented_and_card_income_signs(ctest_t *test) {
    recon_member_t card = rcfx_reason(1, RECON_REASON_CARD_INCOME, 100);
    recon_member_t purchase = rcfx_reason(1, RECON_REASON_UNDOCUMENTED, -100);
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_IN, 100), RCFX_ACCEPTED);
    card.night = rcfx_day("2026-10-07");
    purchase.undocumented = RECON_UNDOCUMENTED_PURCHASE;
    CHECK_EQ_U64(test, rcfx_add(&g_world, &card), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, rcfx_add(&g_world, &purchase), RECON_REJECT_SIGN);
    card.amount_cents = -100;
    CHECK_EQ_U64(test, rcfx_add(&g_world, &card), RCFX_ACCEPTED);
}

static void t_allocations_never_pass_the_amount(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, -24581), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, -24000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, -581), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, -580), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_CASH, CASH_OUT, -3251), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, INVOICE, 24581), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, CREDIT, -1501), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, RECON_REQUEST, REQUESTED, 5001), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, INVOICE, 20000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(2, RECON_INVOICE, INVOICE, 4581), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(2, RECON_INVOICE, INVOICE, 4580), RCFX_ACCEPTED);
}

static void t_the_checks_run_in_the_contract_order(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_VOIDED, 999999), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, 99999999), RECON_REJECT_SIGN);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, -24580), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, PROFORMA, -1), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, CREDIT, 99999), RECON_REJECT_SIGN);
}

static void t_count_differences_go_only_with_correction_entries(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_CASH, CASH_CORRECTION, -450), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(1, RECON_REASON_COUNT_DIFFERENCE, 450), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_LINE, LINE_OUT, -10), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(1, RECON_CASH, CASH_OUT, -10), RECON_REJECT_NOT_USABLE);
    CHECK(test, recon_cash_matched(&g_world.recon, &g_world.ledger, CASH_CORRECTION));
    CHECK_EQ_U64(test, add(0, RECON_CASH, CASH_OUT, -3250), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(2, RECON_REASON_COUNT_DIFFERENCE, 3250), RECON_REJECT_NOT_USABLE);
    CHECK_EQ_U64(test, add(0, RECON_LINE, LINE_OUT, -100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, reason(3, RECON_REASON_COUNT_DIFFERENCE, 100), RECON_REJECT_NOT_USABLE);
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
