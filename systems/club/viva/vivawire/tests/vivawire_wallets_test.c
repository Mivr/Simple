#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivawire/tests/vivafx.h"

static void sent_session(viva_session_t *session) {
    memset(session, 0, sizeof *session);
    session->sent = VIVA_SENT_OP;
}

static wallet_balance_t balance_at(size_t index) {
    wallet_balance_t balance;
    if (!vivafx_payload(index, WALLET_PUT_BALANCE, &balance, sizeof balance)) memset(&balance, 0xEE, sizeof balance);
    return balance;
}

static wallet_txn_t txn_at(size_t index) {
    wallet_txn_t txn;
    if (!vivafx_payload(index, WALLET_PUT_TXN, &txn, sizeof txn)) memset(&txn, 0xEE, sizeof txn);
    return txn;
}

static void t_wallets_become_balances_with_the_call_time(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    vivafx_parsed_t parsed;
    wallet_balance_t first, second;
    sent_session(&session);
    parsed = vivafx_parse(&session, VIVA_OP_WALLETS, &arg,
                          "[{'WalletId':402100000001,'IsPrimary':true,'FriendlyName':'Primary','CurrencyCode':'978',"
                          "'Amount':1234.56,'Available':1200.5,'Overdraft':null,'Iban':'BG32ZZZZ00001234567890'},"
                          "{'Overdraft':0.0,'Available':0.0,'Amount':-0.01,'CurrencyCode':975,'IsPrimary':false,"
                          "'WalletId':'402100000002'}]");
    first = balance_at(0);
    second = balance_at(1);
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.commands, 2);
    CHECK_EQ_U64(t, first.wallet, 402100000001ull);
    CHECK_EQ_I64(t, first.amount_cents, 123456);
    CHECK_EQ_I64(t, first.available_cents, 120050);
    CHECK_EQ_I64(t, first.overdraft_cents, 0);
    CHECK_EQ_I64(t, first.changed_utc, VIVAFX_WINTER_NOW);
    CHECK_EQ_U64(t, first.currency, 978);
    CHECK_EQ_U64(t, first.primary, 1);
    CHECK_EQ_U64(t, second.wallet, 402100000002ull);
    CHECK_EQ_I64(t, second.amount_cents, -1);
    CHECK_EQ_U64(t, second.currency, 975);
    CHECK_EQ_U64(t, second.primary, 0);
    CHECK_EQ_U64(t, parsed.done.rows, 2);
    CHECK_EQ_U64(t, parsed.done.put, 2);
}

static void t_invalid_wallets_are_skipped(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    vivafx_parsed_t parsed;
    sent_session(&session);
    parsed = vivafx_parse(&session, VIVA_OP_WALLETS, &arg,
                          "[{'WalletId':0,'CurrencyCode':978,'Amount':1},"
                          "{'CurrencyCode':978,'Amount':1},"
                          "{'WalletId':9223372036854775808,'CurrencyCode':978,'Amount':1},"
                          "{'WalletId':5,'CurrencyCode':1000,'Amount':1},"
                          "{'WalletId':5,'CurrencyCode':'0','Amount':1},"
                          "{'WalletId':5,'Amount':1},"
                          "{'WalletId':5,'CurrencyCode':978},"
                          "{'WalletId':5,'CurrencyCode':978,'Amount':20000000.01},"
                          "{'WalletId':5,'CurrencyCode':978,'Amount':1,'Available':-20000000.01},"
                          "{'WalletId':5,'CurrencyCode':978,'Amount':1,'IsPrimary':'yes'},"
                          "{'WalletId':5,'CurrencyCode':978,'Amount':1,'WalletId':6},"
                          "{'WalletId':9223372036854775807,'CurrencyCode':978,'Amount':20000000.00}]");
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK_EQ_U64(t, parsed.done.rows, 12);
    CHECK_EQ_U64(t, parsed.done.skipped, 11);
    CHECK_EQ_I64(t, balance_at(0).amount_cents, WALLET_BALANCE_MAX_CENTS);
}

static void add_txn(const char *id, const char *wallet, const char *texts) {
    vivafx_text_add("{'accountTransactionId':'");
    vivafx_text_add(id);
    vivafx_text_add("','created':'2026-11-28T10:00:00.1234567+02:00','walletId':");
    vivafx_text_add(wallet);
    vivafx_text_add(",'typeId':3,'subTypeId':5,'amount':-1.25,'targetAmount':1000.00");
    vivafx_text_add(texts);
    vivafx_text_add(",'currencyCode':'978','isAuthorization':false}");
}

static void t_a_short_transaction_page_completes_the_list(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    vivafx_parsed_t parsed;
    wallet_txn_t first, second;
    sent_session(&session);
    vivafx_text_reset();
    vivafx_text_add("[");
    add_txn("5e6f7a8b-9c0d-4e1f-a2b3-c4d5e6f70801", "402100000001",
            ",'userDescription':'Monthly fee\\tfor the venue','counterPart':'ignored'");
    vivafx_text_add(",");
    add_txn("5e6f7a8b-9c0d-4e1f-a2b3-c4d5e6f70802", "'402100000001'",
            ",'userDescription':null,'counterPart':'Example Supplier Ltd'");
    vivafx_text_add(",{'accountTransactionId':'5e6f7a8b-9c0d-4e1f-a2b3-c4d5e6f70803','walletId':1}]");
    arg.page = 2;
    parsed = vivafx_parse_body(&session, VIVA_OP_ACCOUNT_TXNS, &arg, 200, vivafx_text());
    first = txn_at(0);
    second = txn_at(1);
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.commands, 2);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.done.flags, VIVA_DONE_LIST_COMPLETE);
    CHECK_EQ_U64(t, first.txn_id[15], 0x01);
    CHECK_EQ_I64(t, first.created_utc, 1795860000 - 7200);
    CHECK_EQ_I64(t, first.amount_cents, -125);
    CHECK_EQ_I64(t, first.balance_after_cents, 100000);
    CHECK_EQ_U64(t, first.wallet, 402100000001ull);
    CHECK_EQ_U64(t, first.type, 3);
    CHECK_EQ_U64(t, first.subtype, 5);
    CHECK_EQ_U64(t, first.text_len, 20);
    CHECK_EQ_MEM(t, first.text, 20, "Monthly fee for the ", 20);
    CHECK_EQ_U64(t, second.text_len, 20);
    CHECK_EQ_MEM(t, second.text, 20, "Example Supplier Ltd", 20);
}

static void t_a_full_transaction_page_asks_for_more(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    vivafx_parsed_t parsed;
    size_t index;
    sent_session(&session);
    vivafx_text_reset();
    vivafx_text_add("[");
    for (index = 0; index < VIVA_TXN_PAGE_ROWS; index++) {
        if (index > 0) vivafx_text_add(",");
        add_txn("5e6f7a8b-9c0d-4e1f-a2b3-c4d5e6f70801", "7", "");
    }
    vivafx_text_add("]");
    arg.page = 1;
    parsed = vivafx_parse_body(&session, VIVA_OP_ACCOUNT_TXNS, &arg, 200, vivafx_text());
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.commands, VIVA_TXN_PAGE_ROWS);
    CHECK_EQ_U64(t, parsed.done.rows, VIVA_TXN_PAGE_ROWS);
    CHECK_EQ_U64(t, parsed.done.flags, 0);
    CHECK_EQ_U64(t, txn_at(0).text_len, 0);
}

static void t_an_empty_transaction_page_completes_the_list(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    vivafx_parsed_t parsed;
    sent_session(&session);
    arg.page = 4;
    parsed = vivafx_parse(&session, VIVA_OP_ACCOUNT_TXNS, &arg, "[]");
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.done.flags, VIVA_DONE_LIST_COMPLETE);
}

CTEST_SUITE("vivawire_wallets",
            {"wallets_become_balances_with_the_call_time", t_wallets_become_balances_with_the_call_time},
            {"invalid_wallets_are_skipped", t_invalid_wallets_are_skipped},
            {"a_short_transaction_page_completes_the_list", t_a_short_transaction_page_completes_the_list},
            {"a_full_transaction_page_asks_for_more", t_a_full_transaction_page_asks_for_more},
            {"an_empty_transaction_page_completes_the_list", t_an_empty_transaction_page_completes_the_list})
