#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivawire/tests/vivafx.h"

static const char merchant_basic[] = "Basic ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ==";
static const char account_basic[] = "Basic YWNjdC1jbGllbnQ6YWNjdC1zM2NyZXQ=";
static const char search_path[] = "/dataservices/v2/accounttransactions/Search?PageSize=500&Page=3&OrderBy=Ascending";

typedef struct {
    const char *method;
    const char *host;
    const char *path;
    const char *type;
    const char *auth;
    const char *body;
} expected_t;

static bool request_is(const club_request_t *request, const expected_t *expected) {
    return vivafx_inside_scratch(request) && vivafx_is(request->method, expected->method) &&
           vivafx_is(request->host, expected->host) && vivafx_is(request->path, expected->path) &&
           vivafx_is(request->content_type, expected->type) && vivafx_is(request->authorization, expected->auth) &&
           vivafx_is(request->body, expected->body);
}

static viva_arg_t window_arg(int64_t now, int64_t from, int64_t to) {
    viva_arg_t arg = vivafx_arg(now);
    arg.from_utc = from;
    arg.to_utc = to;
    return arg;
}

static void use_account_keys(void) {
    vivafx_config_default();
    vivafx_config_set("VIVA_ACCOUNT_CLIENT_ID", vivafx_client);
    vivafx_config_set("VIVA_ACCOUNT_CLIENT_SECRET", vivafx_secret);
}

static void t_sales_asks_the_window_in_winter_local_time(ctest_t *t) {
    static const expected_t expected = {"GET", "www.vivapayments.com",
                                        "/api/transactions?dateFrom=2026-11-28T12:00:00&dateTo=2026-11-29T12:00:00",
                                        "", merchant_basic, ""};
    static viva_session_t session;
    viva_arg_t arg = window_arg(VIVAFX_WINTER_NOW, VIVAFX_WINTER_FROM, VIVAFX_WINTER_TO);
    club_request_t request;
    memset(&session, 0, sizeof session);
    vivafx_config_default();
    CHECK(t, vivafx_build(&session, VIVA_OP_SALES, &arg, &request));
    CHECK(t, request_is(&request, &expected));
    CHECK_EQ_U64(t, session.sent, VIVA_SENT_OP);
    CHECK_EQ_I64(t, session.window_from_utc, VIVAFX_WINTER_FROM);
    CHECK_EQ_I64(t, session.window_to_utc, VIVAFX_WINTER_TO);
}

static void t_sales_asks_the_window_in_summer_local_time(ctest_t *t) {
    static const expected_t expected = {"GET", "www.vivapayments.com",
                                        "/api/transactions?dateFrom=2026-07-12T12:00:00&dateTo=2026-07-13T12:00:00",
                                        "", merchant_basic, ""};
    static viva_session_t session;
    viva_arg_t arg = window_arg(VIVAFX_SUMMER_NOW, VIVAFX_SUMMER_FROM, VIVAFX_SUMMER_TO);
    club_request_t request;
    memset(&session, 0, sizeof session);
    vivafx_config_default();
    CHECK(t, vivafx_build(&session, VIVA_OP_SALES, &arg, &request));
    CHECK(t, request_is(&request, &expected));
}

static void t_wallets_and_beneficiaries_are_plain_gets(ctest_t *t) {
    static const expected_t wallets = {"GET", "www.vivapayments.com", "/api/wallets", "", merchant_basic, ""};
    static const expected_t payees = {"GET", "www.vivapayments.com", "/api/bankaccounts", "", merchant_basic, ""};
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    club_request_t request;
    memset(&session, 0, sizeof session);
    vivafx_config_default();
    CHECK(t, vivafx_build(&session, VIVA_OP_WALLETS, &arg, &request));
    CHECK(t, request_is(&request, &wallets));
    CHECK(t, vivafx_build(&session, VIVA_OP_BENEFICIARIES, &arg, &request));
    CHECK(t, request_is(&request, &payees));
    CHECK_EQ_U64(t, session.sent, VIVA_SENT_OP);
}

static void t_the_configured_start_is_the_noon_of_sales_from(ctest_t *t) {
    static const expected_t expected = {"GET", "www.vivapayments.com",
                                        "/api/transactions?dateFrom=2026-10-01T12:00:00&dateTo=2026-10-01T12:30:00",
                                        "", merchant_basic, ""};
    static viva_session_t session;
    viva_arg_t arg = window_arg(VIVAFX_WINTER_NOW, 0, 0);
    club_request_t request;
    memset(&session, 0, sizeof session);
    vivafx_config_default();
    vivafx_config_set("VIVA_SALES_FROM", "2026-10-01");
    arg.flags = VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW;
    CHECK(t, vivafx_build(&session, VIVA_OP_SALES, &arg, &request));
    CHECK(t, request_is(&request, &expected));
    CHECK_EQ_I64(t, session.window_from_utc, 1790845200);
    CHECK_EQ_I64(t, session.window_to_utc, 1790845200 + 1800);
}

static void t_without_sales_from_the_start_is_seven_days_back(ctest_t *t) {
    static const expected_t expected = {"GET", "www.vivapayments.com",
                                        "/api/transactions?dateFrom=2026-11-23T12:00:00&dateTo=2026-11-23T12:30:00",
                                        "", merchant_basic, ""};
    static viva_session_t session;
    viva_arg_t arg = window_arg(VIVAFX_WINTER_NOW, 0, 0);
    club_request_t request;
    memset(&session, 0, sizeof session);
    vivafx_config_default();
    CHECK(t, vivafx_build(&session, VIVA_OP_SALES, &arg, &request));
    CHECK(t, request_is(&request, &expected));
    CHECK_EQ_I64(t, session.window_from_utc, 1795428000);
}

static void t_a_search_without_a_token_asks_for_the_token(ctest_t *t) {
    static const expected_t expected = {"POST", "accounts.vivapayments.com", "/connect/token",
                                        "application/x-www-form-urlencoded", account_basic,
                                        "grant_type=client_credentials"};
    static viva_session_t session;
    viva_arg_t arg = window_arg(VIVAFX_WINTER_NOW, VIVAFX_WINTER_FROM, 0);
    club_request_t request;
    memset(&session, 0, sizeof session);
    use_account_keys();
    arg.page = 3;
    CHECK(t, vivafx_build(&session, VIVA_OP_ACCOUNT_TXNS, &arg, &request));
    CHECK(t, request_is(&request, &expected));
    CHECK_EQ_U64(t, session.sent, VIVA_SENT_TOKEN);
    CHECK_EQ_U64(t, session.token_state, VIVA_TOKEN_NONE);
}

static bool token_wanted(int64_t expires_utc) {
    static viva_session_t session;
    viva_arg_t arg = window_arg(VIVAFX_WINTER_NOW, VIVAFX_WINTER_FROM, 0);
    club_request_t request;
    memset(&session, 0, sizeof session);
    use_account_keys();
    vivafx_session_token(&session, "tok.en-1", expires_utc);
    arg.page = 3;
    if (!vivafx_build(&session, VIVA_OP_ACCOUNT_TXNS, &arg, &request)) return false;
    return vivafx_is(request.path, "/connect/token") && session.sent == VIVA_SENT_TOKEN && session.token_len == 0;
}

static void t_an_expired_token_or_one_inside_the_margin_is_replaced(ctest_t *t) {
    CHECK(t, token_wanted(VIVAFX_WINTER_NOW - 1));
    CHECK(t, token_wanted(VIVAFX_WINTER_NOW + VIVA_TOKEN_MARGIN_S));
    CHECK(t, !token_wanted(VIVAFX_WINTER_NOW + VIVA_TOKEN_MARGIN_S + 1));
}

static void t_the_search_carries_the_bearer_and_the_window_with_offsets(ctest_t *t) {
    static const expected_t expected = {
        "POST", "api.vivapayments.com", search_path, "application/json", "Bearer tok.en-1",
        "{\"DateFrom\":\"2026-11-28T12:00:00+02:00\",\"DateTo\":\"2026-11-30T12:00:00+02:00\",\"WalletId\":4471002}"};
    static viva_session_t session;
    viva_arg_t arg = window_arg(VIVAFX_WINTER_NOW, VIVAFX_WINTER_FROM, 0);
    club_request_t request;
    memset(&session, 0, sizeof session);
    use_account_keys();
    vivafx_session_token(&session, "tok.en-1", VIVAFX_WINTER_NOW + 3600);
    arg.page = 3;
    arg.wallet = 4471002;
    CHECK(t, vivafx_build(&session, VIVA_OP_ACCOUNT_TXNS, &arg, &request));
    CHECK(t, request_is(&request, &expected));
    CHECK_EQ_U64(t, session.sent, VIVA_SENT_OP);
    CHECK_EQ_U64(t, session.token_len, 8);
    CHECK_EQ_I64(t, session.window_to_utc, VIVAFX_WINTER_NOW);
}

static void t_the_search_leaves_out_wallet_zero_and_reads_summer_offsets(ctest_t *t) {
    static const expected_t expected = {
        "POST", "api.vivapayments.com", search_path, "application/json", "Bearer tok.en-1",
        "{\"DateFrom\":\"2026-07-12T12:00:00+03:00\",\"DateTo\":\"2026-07-13T12:00:00+03:00\"}"};
    static viva_session_t session;
    viva_arg_t arg = window_arg(VIVAFX_SUMMER_NOW, VIVAFX_SUMMER_FROM, VIVAFX_SUMMER_TO);
    club_request_t request;
    memset(&session, 0, sizeof session);
    use_account_keys();
    vivafx_session_token(&session, "tok.en-1", VIVAFX_SUMMER_NOW + 3600);
    arg.page = 3;
    CHECK(t, vivafx_build(&session, VIVA_OP_ACCOUNT_TXNS, &arg, &request));
    CHECK(t, request_is(&request, &expected));
}

static void t_the_search_from_zero_starts_at_the_configured_start(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = window_arg(VIVAFX_WINTER_NOW, 0, 0);
    club_request_t request;
    memset(&session, 0, sizeof session);
    use_account_keys();
    vivafx_session_token(&session, "tok.en-1", VIVAFX_WINTER_NOW + 3600);
    arg.page = 1;
    CHECK(t, vivafx_build(&session, VIVA_OP_ACCOUNT_TXNS, &arg, &request));
    CHECK(t, vivafx_is(request.body, "{\"DateFrom\":\"2026-11-23T12:00:00+02:00\",\"DateTo\":\"2026-11-30T12:00:00+02:00\"}"));
    CHECK_EQ_I64(t, session.window_from_utc, 1795428000);
}

static void t_the_till_terminals_are_copied_into_the_session(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    club_request_t request;
    memset(&session, 0, sizeof session);
    vivafx_config_default();
    vivafx_config_set("VIVA_TILL_TERMINALS", "16000001,16000002");
    CHECK(t, vivafx_build(&session, VIVA_OP_WALLETS, &arg, &request));
    CHECK_EQ_U64(t, session.n_terminals, 2);
    CHECK_EQ_U64(t, session.terminals[0], 16000001);
    CHECK_EQ_U64(t, session.terminals[1], 16000002);
    CHECK_EQ_U64(t, session.terminals[2], 0);
}

CTEST_SUITE("vivawire_build", {"sales_asks_the_window_in_winter_local_time", t_sales_asks_the_window_in_winter_local_time},
            {"sales_asks_the_window_in_summer_local_time", t_sales_asks_the_window_in_summer_local_time},
            {"wallets_and_beneficiaries_are_plain_gets", t_wallets_and_beneficiaries_are_plain_gets},
            {"the_configured_start_is_the_noon_of_sales_from", t_the_configured_start_is_the_noon_of_sales_from},
            {"without_sales_from_the_start_is_seven_days_back", t_without_sales_from_the_start_is_seven_days_back},
            {"a_search_without_a_token_asks_for_the_token", t_a_search_without_a_token_asks_for_the_token},
            {"an_expired_token_or_one_inside_the_margin_is_replaced",
             t_an_expired_token_or_one_inside_the_margin_is_replaced},
            {"the_search_carries_the_bearer_and_the_window_with_offsets",
             t_the_search_carries_the_bearer_and_the_window_with_offsets},
            {"the_search_leaves_out_wallet_zero_and_reads_summer_offsets",
             t_the_search_leaves_out_wallet_zero_and_reads_summer_offsets},
            {"the_search_from_zero_starts_at_the_configured_start", t_the_search_from_zero_starts_at_the_configured_start},
            {"the_till_terminals_are_copied_into_the_session", t_the_till_terminals_are_copied_into_the_session})
