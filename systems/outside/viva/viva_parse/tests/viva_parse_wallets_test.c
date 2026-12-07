#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

static bank_wallet_balance balance_at(uint32_t nth) {
    bank_wallet_balance balance;
    if (!bench_take(OUTSIDE_FOREIGN_BANK_WALLET_PUT_BALANCE, nth, &balance, sizeof balance)) {
        memset(&balance, 0xEE, sizeof balance);
    }
    return balance;
}

static bank_wallet_txn txn_at(uint32_t nth) {
    bank_wallet_txn txn;
    if (!bench_take(OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, nth, &txn, sizeof txn)) memset(&txn, 0xEE, sizeof txn);
    return txn;
}

static void t_wallets_become_balances_with_the_call_time(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    bank_wallet_balance first, second;
    CHECK(test, viva_parse_bench_open());
    parsed = bench_parse(VIVA_OP_WALLETS, &arg, 200,
                         fx_json("[{'WalletId':402100000001,'IsPrimary':true,'FriendlyName':'Primary','CurrencyCode':'978',"
                                 "'Amount':1234.56,'Available':1200.5,'Overdraft':null,'Iban':'BG32ZZZZ00001234567890'},"
                                 "{'Overdraft':0.0,'Available':0.0,'Amount':-0.01,'CurrencyCode':975,'IsPrimary':false,"
                                 "'WalletId':'402100000002'}]"));
    first = balance_at(0);
    second = balance_at(1);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.commands, 2);
    CHECK_EQ_U64(test, first.wallet, 402100000001ull);
    CHECK_EQ_I64(test, first.amount_cents, 123456);
    CHECK_EQ_I64(test, first.available_cents, 120050);
    CHECK_EQ_I64(test, first.overdraft_cents, 0);
    CHECK_EQ_I64(test, first.changed_utc, BENCH_NOW);
    CHECK_EQ_U64(test, first.currency, 978);
    CHECK_EQ_U64(test, first.primary, 1);
    CHECK_EQ_U64(test, second.wallet, 402100000002ull);
    CHECK_EQ_I64(test, second.amount_cents, -1);
    CHECK_EQ_U64(test, second.currency, 975);
    CHECK_EQ_U64(test, second.primary, 0);
    CHECK_EQ_U64(test, parsed.done.rows, 2);
    CHECK_EQ_U64(test, parsed.done.put, 2);
    CHECK_EQ_I64(test, parsed.done.from_utc, 0);
}

static void t_invalid_wallets_are_skipped(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = bench_parse(VIVA_OP_WALLETS, &arg, 200,
                         fx_json("[{'WalletId':0,'CurrencyCode':978,'Amount':1},"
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
                                 "{'WalletId':9223372036854775807,'CurrencyCode':978,'Amount':20000000.00}]"));
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_U64(test, parsed.done.rows, 12);
    CHECK_EQ_U64(test, parsed.done.skipped, 11);
    CHECK_EQ_I64(test, balance_at(0).amount_cents, BANK_BALANCE_MAX_CENTS);
}

static core_str_t short_page(void) {
    viva_parse_fx_reset();
    fx_put("[");
    fx_txn("5e6f7a8b-9c0d-4e1f-a2b3-c4d5e6f70801", "402100000001",
           ",'userDescription':'Monthly fee\\tfor the venue','counterPart':'ignored'");
    fx_put(",");
    fx_txn("5e6f7a8b-9c0d-4e1f-a2b3-c4d5e6f70802", "'402100000001'",
           ",'userDescription':null,'counterPart':'Example Supplier Ltd'");
    fx_put(",{'accountTransactionId':'5e6f7a8b-9c0d-4e1f-a2b3-c4d5e6f70803','walletId':1}]");
    return fx_doc();
}

static void t_a_short_transaction_page_completes_the_list(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    bank_wallet_txn first, second;
    CHECK(test, viva_parse_bench_open());
    arg.page = 2;
    parsed = bench_parse(VIVA_OP_ACCOUNT_TXNS, &arg, 200, short_page());
    first = txn_at(0);
    second = txn_at(1);
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.commands, 2);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.done.flags, VIVA_DONE_LIST_COMPLETE);
    CHECK_EQ_U64(test, first.txn_id[15], 0x01);
    CHECK_EQ_I64(test, first.created_utc, BENCH_WINTER_FROM - 7200);
    CHECK_EQ_I64(test, first.amount_cents, -125);
    CHECK_EQ_I64(test, first.balance_after_cents, 100000);
    CHECK_EQ_U64(test, first.wallet, 402100000001ull);
    CHECK_EQ_U64(test, first.type, 3);
    CHECK_EQ_U64(test, first.subtype, 5);
    CHECK_EQ_U64(test, first.text_len, 20);
    CHECK_EQ_MEM(test, first.text, 20, "Monthly fee for the ", 20);
    CHECK_EQ_U64(test, second.text_len, 20);
    CHECK_EQ_MEM(test, second.text, 20, "Example Supplier Ltd", 20);
}

static void t_a_full_transaction_page_asks_for_more(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    arg.page = 1;
    parsed = bench_parse(VIVA_OP_ACCOUNT_TXNS, &arg, 200, fx_txn_page(VIVA_PARSE_TXN_PAGE_ROWS));
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.commands, VIVA_PARSE_TXN_PAGE_ROWS);
    CHECK_EQ_U64(test, parsed.done.rows, VIVA_PARSE_TXN_PAGE_ROWS);
    CHECK_EQ_U64(test, parsed.done.put, VIVA_PARSE_TXN_PAGE_ROWS);
    CHECK_EQ_U64(test, parsed.done.flags, 0);
    CHECK_EQ_U64(test, txn_at(0).text_len, 0);
    parsed = bench_parse(VIVA_OP_ACCOUNT_TXNS, &arg, 200, fx_txn_page(VIVA_PARSE_TXN_PAGE_ROWS - 1));
    CHECK_EQ_U64(test, parsed.done.flags, VIVA_DONE_LIST_COMPLETE);
}

static void t_an_empty_transaction_page_completes_the_list(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    arg.page = 4;
    parsed = bench_parse(VIVA_OP_ACCOUNT_TXNS, &arg, 200, fx_json("[]"));
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.done.flags, VIVA_DONE_LIST_COMPLETE);
    CHECK_EQ_U64(test, parsed.commands, 0);
}

CTEST_SUITE("viva_parse_wallets",
            {"wallets_become_balances_with_the_call_time", t_wallets_become_balances_with_the_call_time},
            {"invalid_wallets_are_skipped", t_invalid_wallets_are_skipped},
            {"a_short_transaction_page_completes_the_list", t_a_short_transaction_page_completes_the_list},
            {"a_full_transaction_page_asks_for_more", t_a_full_transaction_page_asks_for_more},
            {"an_empty_transaction_page_completes_the_list", t_an_empty_transaction_page_completes_the_list})
