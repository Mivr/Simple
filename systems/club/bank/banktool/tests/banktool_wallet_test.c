#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/banktool/tests/bkfx.h"

enum { MANY_PAYEES = 128 };

static const char stools_id[] = "c4a07b21-5e6f-4a1b-9c2d-3e4f5a6b7c8d";

static bool starts(const char *text, const char *prefix) {
    return strncmp(text, prefix, strlen(prefix)) == 0;
}

static bool story(void) {
    int64_t seen = bkfx_local("2026-11-30", 14, 5);
    wallet_balance_t balance;
    if (!bkfx_open(bkfx_local("2026-11-30", 14, 30))) return false;
    memset(&balance, 0, sizeof balance);
    balance.wallet = 100000000001u;
    balance.amount_cents = -1250;
    balance.available_cents = 48750;
    balance.overdraft_cents = 50000;
    balance.changed_utc = seen;
    balance.currency = 978;
    if (!bkfx_put_balance(&balance)) return false;
    if (!bkfx_payee(bkfx_ice_id, bkfx_ice_iban, "Ice supplier", "Example Ice Ltd", false)) return false;
    if (!bkfx_payee(bkfx_sound_id, bkfx_sound_iban, "Sound rental", "Example Audio Ltd", true)) return false;
    if (!bkfx_payee(stools_id, bkfx_other_iban, "Bar stools", "Example Seating Ltd", false)) return false;
    return bkfx_payees_end(bkfx_sound_id);
}

static void t_nothing_read_says_so(ctest_t *t) {
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    CHECK_EQ_STR(t, bkfx_ok("get_wallet", "{}"), "Viva wallet: not read from Viva yet; see get_sync_status.\n");
}

static void t_archived_beneficiaries_only_when_asked_and_gone_never(ctest_t *t) {
    CHECK(t, story());
    CHECK_EQ_STR(t, bkfx_ok("get_wallet", "{\"include_archived\":false}"),
                 "Viva wallet: 1 wallet, 1 saved beneficiary.\n"
                 "Wallet 100000000001 (EUR): balance -12.50 EUR, available 487.50 EUR, overdraft 500.00 EUR; as of "
                 "2026-11-30 14:05.\n"
                 "Saved beneficiaries:\n"
                 "- beneficiary_id 3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d | Ice supplier | Example Ice Ltd | IBAN "
                 "BG95EXMP12341012345678\n"
                 "Wallet transactions: not available yet (Viva has not issued the credentials to read them).\n");
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("get_wallet", "{\"include_archived\":true}"), 0),
                 "Viva wallet: 1 wallet, 2 saved beneficiaries.");
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("get_wallet", "{\"include_archived\":true}"), 4),
                 "- beneficiary_id 9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f | Sound rental | Example Audio Ltd | IBAN "
                 "BG73TEST56781098765432 | archived");
    CHECK(t, strstr(bkfx_ok("get_wallet", "{\"include_archived\":true}"), "Bar stools") == NULL);
}

static void t_the_block_names_saved_archived_and_unsaved_ibans(ctest_t *t) {
    char args[256];
    CHECK(t, story());
    snprintf(args, sizeof args, "{\"iban\":\"%s\",\"amount\":5,\"reason\":\"x\",\"due_date\":\"2026-12-05\"}",
             bkfx_sound_iban);
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("request_payment", args), 1),
                 "  Beneficiary: Sound rental (saved as Example Audio Ltd), IBAN BG73TEST56781098765432 (archived in "
                 "the app; restore it there first)");
    snprintf(args, sizeof args, "{\"iban\":\"%s\",\"amount\":5,\"reason\":\"x\",\"due_date\":\"2026-12-05\"}",
             bkfx_other_iban);
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("request_payment", args), 1),
                 "  Beneficiary: not saved in the Viva app; add IBAN BG15XMPL98765432109876 as a new beneficiary there "
                 "first.");
    CHECK(t, strstr(bkfx_ok("list_payment_requests", "{}"), "| 5.00 EUR | not saved in Viva | IBAN BG15XMPL98765432109876 |") !=
                 NULL);
    snprintf(args, sizeof args, "{\"iban\":\"%s\",\"amount\":5,\"reason\":\"x\",\"due_date\":\"2026-12-05\"}",
             bkfx_ice_iban);
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("request_payment", args), 1),
                 "  Beneficiary: Ice supplier (saved as Example Ice Ltd), IBAN BG95EXMP12341012345678");
}

static void t_a_name_equal_to_the_friendly_name_is_shown_once(ctest_t *t) {
    char args[256];
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    CHECK(t, bkfx_payee(bkfx_ice_id, bkfx_ice_iban, "Example Ice Ltd", "Example Ice Ltd", false));
    snprintf(args, sizeof args, "{\"beneficiary_id\":\"%s\",\"amount\":5,\"reason\":\"x\",\"due_date\":\"2026-12-05\"}",
             bkfx_ice_id);
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("request_payment", args), 1),
                 "  Beneficiary: Example Ice Ltd, IBAN BG95EXMP12341012345678");
    CHECK_EQ_STR(t, bkfx_line(bkfx_ok("get_wallet", "{}"), 1), "Saved beneficiaries:");
}

static void t_wallet_transactions_are_listed_newest_first_by_local_day(ctest_t *t) {
    const char *text;
    CHECK(t, story());
    CHECK(t, bkfx_txn(1, bkfx_local("2026-11-20", 9, 0), 250000, "Payout"));
    CHECK(t, bkfx_txn(2, bkfx_local("2026-11-25", 23, 30), -1250, ""));
    CHECK(t, bkfx_txn(3, bkfx_local("2026-11-29", 10, 0), -1250, "Card fees"));
    text = bkfx_ok("get_wallet", "{}");
    CHECK_EQ_STR(t, bkfx_line(text, 4), "Wallet transactions 2026-11-20 to 2026-11-30: 3.");
    CHECK(t, starts(bkfx_line(text, 5), "- 2026-11-29 10:00 -12.50 EUR | balance after 1000.00 EUR | type 2/3 | Card fees | id "));
    CHECK(t, starts(bkfx_line(text, 6), "- 2026-11-25 23:30 -12.50 EUR | balance after 1000.00 EUR | type 2/3 | - | id "));
    CHECK(t, starts(bkfx_line(text, 7), "- 2026-11-20 09:00 +2500.00 EUR | "));
    text = bkfx_ok("get_wallet", "{\"from_date\":\"2026-11-25\",\"to_date\":\"2026-11-25\"}");
    CHECK_EQ_STR(t, bkfx_line(text, 4), "Wallet transactions 2026-11-25 to 2026-11-25: 1.");
    text = bkfx_ok("get_wallet", "{\"from_date\":\"2026-11-21\"}");
    CHECK_EQ_STR(t, bkfx_line(text, 4), "Wallet transactions 2026-11-21 to 2026-11-30: 2.");
    text = bkfx_ok("get_wallet", "{\"to_date\":\"2026-11-24\"}");
    CHECK_EQ_STR(t, bkfx_line(text, 4), "Wallet transactions 2026-11-20 to 2026-11-24: 1.");
}

static void t_many_beneficiaries_stop_at_the_text_budget(ctest_t *t) {
    char account[40], friendly[64], name[64];
    const char *text;
    uint32_t position;
    bool added = true;
    CHECK(t, bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    for (position = 0; position < MANY_PAYEES; position++) {
        snprintf(account, sizeof account, "%08x-0000-4000-8000-000000000000", position + 1u);
        snprintf(friendly, sizeof friendly, "Friendly name %03u of a supplier with a long name..........", position);
        snprintf(name, sizeof name, "Beneficiary name %03u of a supplier, as long as allowed.....", position);
        friendly[WALLET_NAME_MAX] = 0;
        name[WALLET_NAME_MAX] = 0;
        added = added && bkfx_payee(account, bkfx_ice_iban, friendly, name, false);
    }
    CHECK(t, added);
    text = bkfx_ok("get_wallet", "{}");
    CHECK(t, bkfx_text_len() <= BANKTOOL_TEXT_BUDGET);
    CHECK_EQ_STR(t, bkfx_line(text, 0), "Viva wallet: 0 wallets, 128 saved beneficiaries.");
    CHECK(t, strstr(text, " more saved beneficiaries not shown.\nWallet transactions: not available yet") != NULL);
}

CTEST_SUITE("banktool_wallet", {"nothing_read_says_so", t_nothing_read_says_so},
            {"archived_beneficiaries_only_when_asked_and_gone_never",
             t_archived_beneficiaries_only_when_asked_and_gone_never},
            {"the_block_names_saved_archived_and_unsaved_ibans", t_the_block_names_saved_archived_and_unsaved_ibans},
            {"a_name_equal_to_the_friendly_name_is_shown_once", t_a_name_equal_to_the_friendly_name_is_shown_once},
            {"wallet_transactions_are_listed_newest_first_by_local_day",
             t_wallet_transactions_are_listed_newest_first_by_local_day},
            {"many_beneficiaries_stop_at_the_text_budget", t_many_beneficiaries_stop_at_the_text_budget})
