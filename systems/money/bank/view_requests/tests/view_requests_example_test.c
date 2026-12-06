#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

static const char request_example[] =
    "Requested payment 12; not paid yet. Pay it in the Viva app:\n"
    "  Beneficiary: Ice supplier (saved as Example Ice Ltd), IBAN BG95EXMP12341012345678\n"
    "  Amount: 245.80 EUR\n"
    "  Reason: Invoice 0000001234 of 2026-11-20\n"
    "Due 2026-12-05.\n"
    "Invoices: 31 (together 245.80 EUR).\n"
    "When it is paid, call mark_payment_paid with request_id 12.\n";

static const char list_example[] =
    "2 open payment requests.\n"
    "Request 12 | open | 245.80 EUR | Ice supplier (saved as Example Ice Ltd) | IBAN BG95EXMP12341012345678 | due "
    "2026-12-05 | reason: Invoice 0000001234 of 2026-11-20 | by Ana Petrova 2026-11-30 14:10\n"
    "Request 9 | open, OVERDUE | 600.00 EUR | not saved in Viva | IBAN BG73TEST56781098765432 | due 2026-11-25 | "
    "reason: Sound rental November | by Boris Kolev 2026-11-18 11:02\n";

static bool cancelled_requests(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t request = money_bank_request_count(rqb_bank()) + 1u;
        if (!rqb_request(RQB_ANA, rqb_other_iban, 1200, "2026-12-20") || !rqb_cancel(request, RQB_ANA)) return false;
    }
    return true;
}

static bool list_story(void) {
    rqb_new sound = {.person = RQB_BORIS, .iban = rqb_sound_iban, .due = "2026-11-25", .reason = "Sound rental November",
                     .cents = 60000};
    rqb_new ice = {.person = RQB_ANA, .iban = rqb_ice_iban, .due = "2026-12-05", .reason = "Invoice 0000001234 of 2026-11-20",
                   .cents = 24580};
    if (!rqb_open() || !rqb_person(RQB_ANA, "Ana Petrova") || !rqb_person(RQB_BORIS, "Boris Kolev")) return false;
    if (!rqb_payee(rqb_ice_id, rqb_ice_iban, "Ice supplier", "Example Ice Ltd")) return false;
    rqb_set_now(rqb_local("2026-11-10", 9, 0));
    if (!cancelled_requests(8)) return false;
    rqb_set_now(rqb_local("2026-11-18", 11, 2));
    if (!rqb_add(&sound)) return false;
    if (!cancelled_requests(2)) return false;
    rqb_set_now(rqb_local("2026-11-30", 14, 10));
    if (!rqb_add(&ice)) return false;
    rqb_set_now(rqb_local("2026-11-30", 15, 0));
    return true;
}

static bool fillers_then_invoice(uint32_t number, int32_t gross_cents) {
    for (uint32_t index = 1; index < number; index++) {
        if (rqb_invoice(0, INVOICES_KIND_INVOICE) != index) return false;
    }
    return rqb_invoice(gross_cents, INVOICES_KIND_INVOICE) == number;
}

static void t_the_request_payment_example_is_exact(ctest_t *test) {
    bank_answered_requests answered = rqb_done(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, 12);
    CHECK(test, rqb_open());
    CHECK(test, rqb_payee(rqb_ice_id, rqb_ice_iban, "Ice supplier", "Example Ice Ltd"));
    CHECK(test, fillers_then_invoice(31, 24580));
    answered.amount_cents = 24580;
    answered.due_day = rqb_day("2026-12-05");
    answered.iban_len = (uint8_t)strlen(rqb_ice_iban);
    memcpy(answered.iban, rqb_ice_iban, answered.iban_len);
    answered.invoice_count = 1;
    answered.invoices[0] = 31;
    CHECK(test, rqb_says(&answered, "Invoice 0000001234 of 2026-11-20", request_example));
}

static void t_the_list_example_is_exact(ctest_t *test) {
    bank_answered_requests open = rqb_list("open", 0, 0);
    CHECK(test, list_story());
    CHECK(test, rqb_says(&open, "", list_example));
}

CTEST_SUITE("view_requests_example",
            {"the_request_payment_example_is_exact", t_the_request_payment_example_is_exact},
            {"the_list_example_is_exact", t_the_list_example_is_exact})
