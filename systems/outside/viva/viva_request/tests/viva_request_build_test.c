#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_request/tests/viva_request_direct.h"

static const char search_path[] = "/dataservices/v2/accounttransactions/Search?PageSize=500&Page=3&OrderBy=Ascending";

static void configured_start(int32_t day) {
    viva_parse_config config;
    memset(&config, 0, sizeof config);
    config.start_day = day;
    config.start_set = 1;
    bench_set_config(&config);
}

static void t_sales_asks_the_window_in_winter_local_time(ctest_t *test) {
    const bench_expected expected = {"GET", "www.vivapayments.com",
                                     "/api/transactions?dateFrom=2026-11-28T12:00:00&dateTo=2026-11-29T12:00:00", "",
                                     fx_merchant_basic, ""};
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, BENCH_WINTER_TO);
    CHECK(test, viva_request_bench_open());
    CHECK(test, viva_request_bench_built_as(VIVA_OP_SALES, &arg, &expected));
}

static void t_sales_asks_the_window_in_summer_local_time(ctest_t *test) {
    const bench_expected expected = {"GET", "www.vivapayments.com",
                                     "/api/transactions?dateFrom=2026-07-12T12:00:00&dateTo=2026-07-13T12:00:00", "",
                                     fx_merchant_basic, ""};
    viva_arg arg = bench_window(BENCH_SUMMER_NOW, BENCH_SUMMER_FROM, BENCH_SUMMER_TO);
    CHECK(test, viva_request_bench_open());
    CHECK(test, viva_request_bench_built_as(VIVA_OP_SALES, &arg, &expected));
}

static void t_wallets_and_beneficiaries_are_plain_gets(ctest_t *test) {
    const bench_expected wallets = {"GET", "www.vivapayments.com", "/api/wallets", "", fx_merchant_basic, ""};
    const bench_expected payees = {"GET", "www.vivapayments.com", "/api/bankaccounts", "", fx_merchant_basic, ""};
    viva_arg arg = viva_request_bench_arg(BENCH_WINTER_NOW);
    CHECK(test, viva_request_bench_open());
    CHECK(test, viva_request_bench_built_as(VIVA_OP_WALLETS, &arg, &wallets));
    CHECK(test, viva_request_bench_built_as(VIVA_OP_BENEFICIARIES, &arg, &payees));
}

static void t_the_configured_start_is_the_noon_of_sales_from(ctest_t *test) {
    const bench_expected expected = {"GET", "www.vivapayments.com",
                                     "/api/transactions?dateFrom=2026-10-01T12:00:00&dateTo=2026-10-01T12:30:00", "",
                                     fx_merchant_basic, ""};
    viva_arg arg = viva_request_bench_arg(BENCH_WINTER_NOW);
    CHECK(test, viva_request_bench_open());
    configured_start(BENCH_OCTOBER_FIRST);
    arg.flags = VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW;
    CHECK(test, viva_request_bench_built_as(VIVA_OP_SALES, &arg, &expected));
}

static void t_without_sales_from_the_start_is_seven_days_back(ctest_t *test) {
    const bench_expected expected = {"GET", "www.vivapayments.com",
                                     "/api/transactions?dateFrom=2026-11-23T12:00:00&dateTo=2026-11-23T12:30:00", "",
                                     fx_merchant_basic, ""};
    viva_arg arg = viva_request_bench_arg(BENCH_WINTER_NOW);
    int64_t start = 0;
    CHECK(test, viva_request_bench_open());
    CHECK(test, viva_request_bench_built_as(VIVA_OP_SALES, &arg, &expected));
    CHECK(test, viva_request_start_utc(viva_request_bench_config(), BENCH_WINTER_NOW, &start));
    CHECK_EQ_I64(test, start, BENCH_SEVEN_DAYS_BACK_NOON);
}

static void t_a_token_go_asks_for_the_token(ctest_t *test) {
    const bench_expected expected = {"POST", "accounts.vivapayments.com", "/connect/token",
                                     "application/x-www-form-urlencoded", fx_account_basic,
                                     "grant_type=client_credentials"};
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    CHECK(test, viva_request_bench_open());
    arg.page = 3;
    CHECK(test, viva_request_bench_built_as(VIVA_OP_TOKEN, &arg, &expected));
}

static void t_the_search_carries_the_bearer_and_the_window_with_offsets(ctest_t *test) {
    const bench_expected expected = {
        "POST", "api.vivapayments.com", search_path, "application/json", "Bearer tok.en-1",
        "{\"DateFrom\":\"2026-11-28T12:00:00+02:00\",\"DateTo\":\"2026-11-30T12:00:00+02:00\",\"WalletId\":4471002}"};
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, 0);
    CHECK(test, viva_request_bench_open());
    arg.page = 3;
    arg.wallet = 4471002;
    CHECK(test, viva_request_bench_built_as(VIVA_OP_ACCOUNT_TXNS, &arg, &expected));
}

static void t_the_search_leaves_out_wallet_zero_and_reads_summer_offsets(ctest_t *test) {
    const bench_expected expected = {
        "POST", "api.vivapayments.com", search_path, "application/json", "Bearer tok.en-1",
        "{\"DateFrom\":\"2026-07-12T12:00:00+03:00\",\"DateTo\":\"2026-07-13T12:00:00+03:00\"}"};
    viva_arg arg = bench_window(BENCH_SUMMER_NOW, BENCH_SUMMER_FROM, BENCH_SUMMER_TO);
    CHECK(test, viva_request_bench_open());
    arg.page = 3;
    CHECK(test, viva_request_bench_built_as(VIVA_OP_ACCOUNT_TXNS, &arg, &expected));
}

static void t_the_search_from_zero_starts_at_the_configured_start(ctest_t *test) {
    static bench_sent sent;
    viva_arg arg = viva_request_bench_arg(BENCH_WINTER_NOW);
    CHECK(test, viva_request_bench_open());
    arg.page = 1;
    CHECK(test, viva_request_bench_built(VIVA_OP_ACCOUNT_TXNS, &arg, &sent));
    CHECK(test, viva_request_bench_is(sent.body, "{\"DateFrom\":\"2026-11-23T12:00:00+02:00\",\"DateTo\":\"2026-11-30T12:00:00+02:00\"}"));
    configured_start(BENCH_OCTOBER_FIRST);
    CHECK(test, viva_request_bench_built(VIVA_OP_ACCOUNT_TXNS, &arg, &sent));
    CHECK(test, viva_request_bench_is(sent.body, "{\"DateFrom\":\"2026-10-01T12:00:00+03:00\",\"DateTo\":\"2026-11-30T12:00:00+02:00\"}"));
}

static void t_every_list_read_goes_to_a_blob_and_the_token_inline(ctest_t *test) {
    static bench_sent sent;
    viva_arg arg = bench_window(BENCH_WINTER_NOW, BENCH_WINTER_FROM, BENCH_WINTER_TO);
    CHECK(test, viva_request_bench_open());
    arg.page = 1;
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_TOKEN; operation++) {
        CHECK(test, viva_request_bench_built(operation, &arg, &sent));
        CHECK_EQ_U64(test, sent.fixed.to_blob, operation == VIVA_OP_TOKEN ? 0u : 1u);
        CHECK_EQ_U64(test, sent.fixed.capture_bytes > 0, operation == VIVA_OP_TOKEN);
        CHECK_EQ_U64(test, sent.fixed.answer_max, OUTCALL_ANSWER_MAX);
    }
}

static void t_the_fixed_part_copies_the_go_and_caps_the_budget(ctest_t *test) {
    static bench_sent sent;
    viva_arg arg = viva_request_bench_arg(BENCH_WINTER_NOW);
    outcall_go outgoing = viva_request_bench_go_of(VIVA_OP_WALLETS, &arg);
    direct_setup setup = direct_default();
    CHECK(test, viva_request_bench_open());
    outgoing.starts = 7;
    CHECK(test, bench_step_go(&outgoing) == EVTEST_OK && bench_sent_of(&sent));
    CHECK_EQ_U64(test, sent.fixed.starts, 7);
    CHECK_EQ_U64(test, sent.fixed.go_seq, bench_go_seq());
    CHECK_EQ_I64(test, sent.fixed.start_by_us, outgoing.start_by_us);
    CHECK_EQ_I64(test, sent.fixed.deadline_us, outgoing.deadline_us);
    CHECK_EQ_U64(test, sent.fixed.budget_ms, BENCH_BUDGET_MS);
    outgoing.budget_ms = OUTCALL_BUDGET_MAX_MS + 1;
    CHECK(test, direct_go(&outgoing, &setup) && direct_sent(&sent));
    CHECK_EQ_U64(test, sent.fixed.budget_ms, OUTCALL_BUDGET_MAX_MS);
    outgoing.budget_ms = UINT32_MAX;
    CHECK(test, direct_go(&outgoing, &setup) && direct_sent(&sent));
    CHECK_EQ_U64(test, sent.fixed.budget_ms, OUTCALL_BUDGET_MAX_MS);
    outgoing.budget_ms = 0;
    CHECK(test, direct_go(&outgoing, &setup) && direct_sent(&sent));
    CHECK_EQ_U64(test, sent.fixed.budget_ms, 0);
}

CTEST_SUITE("viva_request_build",
            {"sales_asks_the_window_in_winter_local_time", t_sales_asks_the_window_in_winter_local_time},
            {"sales_asks_the_window_in_summer_local_time", t_sales_asks_the_window_in_summer_local_time},
            {"wallets_and_beneficiaries_are_plain_gets", t_wallets_and_beneficiaries_are_plain_gets},
            {"the_configured_start_is_the_noon_of_sales_from", t_the_configured_start_is_the_noon_of_sales_from},
            {"without_sales_from_the_start_is_seven_days_back", t_without_sales_from_the_start_is_seven_days_back},
            {"a_token_go_asks_for_the_token", t_a_token_go_asks_for_the_token},
            {"the_search_carries_the_bearer_and_the_window_with_offsets",
             t_the_search_carries_the_bearer_and_the_window_with_offsets},
            {"the_search_leaves_out_wallet_zero_and_reads_summer_offsets",
             t_the_search_leaves_out_wallet_zero_and_reads_summer_offsets},
            {"the_search_from_zero_starts_at_the_configured_start", t_the_search_from_zero_starts_at_the_configured_start},
            {"every_list_read_goes_to_a_blob_and_the_token_inline", t_every_list_read_goes_to_a_blob_and_the_token_inline},
            {"the_fixed_part_copies_the_go_and_caps_the_budget", t_the_fixed_part_copies_the_go_and_caps_the_budget})
