#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/banktool/tests/bkfx.h"

enum { PAIRED = 70, PLAIN_CENTS = 1280, ODD_CENTS = 1420, TIPPED = 64, STEP_S = 300 };

static const char card_example[] =
    "Night 2026-11-28 (Saturday): final on both sides.\n"
    "Viva card: 912.40 EUR in 71 payments.\n"
    "Receipts paid by card: 897.40 EUR; tips on the receipts: 64.00 EUR.\n"
    "Difference: Viva has 15.00 EUR more than the receipts.\n"
    "Matched one to one: 70 (69 within 10 minutes, 1 within an hour).\n"
    "Viva payments without a receipt: 1, 15.00 EUR.\n"
    "- 2026-11-29 01:12 15.00 EUR terminal 7001 payment 0c5e7a10-1d2b-4c3d-9e4f-5a6b7c8d9e0f\n"
    "Receipts paid by card without a Viva payment: 0, 0.00 EUR.\n"
    "Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night 2026-11-28 keeps "
    "its own record):\n"
    "- 15.00 EUR for the payment at 2026-11-29 01:12: if it was a tip, one tip line of 15.00 EUR paid by card; if "
    "drinks were sold, the drinks at their menu prices, once the owner says what was sold.\n";

static const char wallet_example[] =
    "Viva wallet: 2 wallets, 2 saved beneficiaries.\n"
    "Wallet 100000000001 (primary, EUR): balance 4210.35 EUR, available 4210.35 EUR; as of 2026-11-30 14:05.\n"
    "Wallet 100000000002 (currency 975): balance 0.00, available 0.00; as of 2026-11-30 14:05.\n"
    "Saved beneficiaries:\n"
    "- beneficiary_id 3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d | Ice supplier | Example Ice Ltd | IBAN "
    "BG95EXMP12341012345678\n"
    "- beneficiary_id 9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f | Sound rental | Example Audio Ltd | IBAN "
    "BG73TEST56781098765432\n"
    "Wallet transactions: not available yet (Viva has not issued the credentials to read them).\n";

static const char request_args[] =
    "{\"beneficiary_id\":\"3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d\",\"amount\":245.8,\"reason\":\"Invoice 0000001234 "
    "of 2026-11-20\",\"due_date\":\"2026-12-05\",\"invoice_ids\":[31]}";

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

static bool paired_night(void) {
    int64_t first = bkfx_local("2026-11-28", 22, 0);
    uint32_t position;
    for (position = 0; position < PAIRED; position++) {
        int64_t receipt_utc = first + (int64_t)position * STEP_S;
        bool odd = position == PAIRED - 1u;
        int32_t cents = odd ? ODD_CENTS : PLAIN_CENTS;
        if (!bkfx_receipt(100u + position, receipt_utc, cents, position < TIPPED ? 100 : 0)) return false;
        if (!bkfx_sale(500u + position, receipt_utc + (odd ? 1200 : 60), cents)) return false;
    }
    return true;
}

static bool card_story(void) {
    cardpay_sale_t lone;
    if (!bkfx_open(bkfx_local("2026-11-30", 14, 30)) || !paired_night()) return false;
    lone = bkfx_sale_of(900, bkfx_local("2026-11-29", 1, 12), 1500);
    if (!club_id_from_uuid_text(lone.sale_id, "0c5e7a10-1d2b-4c3d-9e4f-5a6b7c8d9e0f", 36)) return false;
    if (!bkfx_put_sale(&lone)) return false;
    return bkfx_viva_up_to(bkfx_local("2026-11-29", 18, 0)) && bkfx_receipts_up_to(bkfx_local("2026-11-29", 18, 0));
}

static void t_the_card_income_example_is_exact(ctest_t *t) {
    CHECK(t, card_story());
    CHECK_EQ_STR(t, bkfx_ok("get_card_income", "{\"date\":\"2026-11-28\"}"), card_example);
    CHECK_EQ_U64(t, bkfx_submits(), 0);
}

static bool wallet_story(void) {
    int64_t seen = bkfx_local("2026-11-30", 14, 5);
    if (!bkfx_open(bkfx_local("2026-11-30", 14, 30))) return false;
    if (!bkfx_balance(100000000001u, 421035, 978, 1, seen)) return false;
    if (!bkfx_balance(100000000002u, 0, 975, 0, seen)) return false;
    return bkfx_payee(bkfx_ice_id, bkfx_ice_iban, "Ice supplier", "Example Ice Ltd", false) &&
           bkfx_payee(bkfx_sound_id, bkfx_sound_iban, "Sound rental", "Example Audio Ltd", false);
}

static void t_the_wallet_example_is_exact(ctest_t *t) {
    CHECK(t, wallet_story());
    CHECK_EQ_STR(t, bkfx_ok("get_wallet", "{}"), wallet_example);
    CHECK_EQ_STR(t, bkfx_ok("get_wallet", NULL), wallet_example);
    CHECK_EQ_U64(t, bkfx_submits(), 0);
}

static bool earlier_request(uint32_t number) {
    char args[256];
    int written = snprintf(args, sizeof args,
                           "{\"iban\":\"%s\",\"amount\":%u,\"reason\":\"Earlier request %u\","
                           "\"due_date\":\"2026-12-20\"}",
                           bkfx_other_iban, 10u + number, number);
    bool is_error = true;
    if (written <= 0 || (size_t)written >= sizeof args) return false;
    (void)bkfx_call("request_payment", args, &is_error);
    return !is_error;
}

static bool request_story(void) {
    uint32_t number;
    if (!bkfx_open(bkfx_local("2026-11-30", 14, 10))) return false;
    if (!bkfx_payee(bkfx_ice_id, bkfx_ice_iban, "Ice supplier", "Example Ice Ltd", false)) return false;
    for (number = 1; number <= 30; number++) {
        if (bkfx_unread_invoice(number) != number) return false;
    }
    if (bkfx_invoice(31, 24580, bkfx_ice_iban) != 31) return false;
    for (number = 1; number <= 11; number++) {
        if (!earlier_request(number)) return false;
    }
    return true;
}

static void t_the_request_payment_example_is_exact(ctest_t *t) {
    uint32_t before;
    CHECK(t, request_story());
    before = bkfx_submits();
    CHECK_EQ_STR(t, bkfx_ok("request_payment", request_args), request_example);
    CHECK_EQ_U64(t, bkfx_submits() - before, 3);
    CHECK_EQ_U64(t, bkfx_submitted(before), PAYREQ_REQUEST);
    CHECK_EQ_U64(t, bkfx_submitted(before + 1u), PAYREQ_PUT_REASON);
    CHECK_EQ_U64(t, bkfx_submitted(before + 2u), INVOICES_SET_PAYMENT);
}

static bool open_request(const char *iban, const char *amount, const char *reason, const char *due) {
    char args[256];
    bool is_error = true;
    int written = snprintf(args, sizeof args, "{\"iban\":\"%s\",\"amount\":%s,\"reason\":\"%s\",\"due_date\":\"%s\"}",
                           iban, amount, reason, due);
    if (written <= 0 || (size_t)written >= sizeof args) return false;
    (void)bkfx_call("request_payment", args, &is_error);
    return !is_error;
}

static bool cancel(uint32_t request) {
    char args[64];
    bool is_error = true;
    int written = snprintf(args, sizeof args, "{\"request_id\":%u}", request);
    if (written <= 0 || (size_t)written >= sizeof args) return false;
    (void)bkfx_call("cancel_payment_request", args, &is_error);
    return !is_error;
}

static bool cancelled_requests(uint32_t first, uint32_t last) {
    uint32_t number;
    for (number = first; number <= last; number++) {
        if (!open_request(bkfx_other_iban, "12", "To be cancelled", "2026-12-20") || !cancel(number)) return false;
    }
    return true;
}

static bool list_story(void) {
    if (!bkfx_open(bkfx_local("2026-11-10", 9, 0))) return false;
    if (!bkfx_payee(bkfx_ice_id, bkfx_ice_iban, "Ice supplier", "Example Ice Ltd", false)) return false;
    if (!cancelled_requests(1, 8)) return false;
    bkfx_set_now(bkfx_local("2026-11-18", 11, 2));
    bkfx_set_caller(BKFX_BORIS);
    if (!open_request(bkfx_sound_iban, "600", "Sound rental November", "2026-11-25")) return false;
    bkfx_set_caller(BKFX_ANA);
    if (!cancelled_requests(10, 11)) return false;
    bkfx_set_now(bkfx_local("2026-11-30", 14, 10));
    if (!open_request(bkfx_ice_iban, "245.80", "Invoice 0000001234 of 2026-11-20", "2026-12-05")) return false;
    bkfx_set_now(bkfx_local("2026-11-30", 15, 0));
    return true;
}

static void t_the_list_example_is_exact(ctest_t *t) {
    uint32_t before;
    CHECK(t, list_story());
    before = bkfx_submits();
    CHECK_EQ_STR(t, bkfx_ok("list_payment_requests", "{}"), list_example);
    CHECK_EQ_STR(t, bkfx_ok("list_payment_requests", "{\"status\":\"open\"}"), list_example);
    CHECK_EQ_U64(t, bkfx_submits(), before);
}

CTEST_SUITE("banktool_examples", {"the_card_income_example_is_exact", t_the_card_income_example_is_exact},
            {"the_wallet_example_is_exact", t_the_wallet_example_is_exact},
            {"the_request_payment_example_is_exact", t_the_request_payment_example_is_exact},
            {"the_list_example_is_exact", t_the_list_example_is_exact})
