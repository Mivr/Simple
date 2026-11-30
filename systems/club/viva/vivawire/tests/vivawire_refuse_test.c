#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivawire/tests/vivafx.h"

enum { SENTINEL = 0x5A };

static club_request_t sentinel_request(void) {
    club_request_t request;
    memset(&request, SENTINEL, sizeof request);
    return request;
}

static bool request_untouched(const club_request_t *request) {
    club_request_t sentinel = sentinel_request();
    return memcmp(request, &sentinel, sizeof sentinel) == 0;
}

static viva_arg_t sales_arg(int64_t from, int64_t to) {
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    arg.from_utc = from;
    arg.to_utc = to;
    return arg;
}

static bool refused_wanted(const club_net_wanted_t *wanted, size_t cap) {
    static viva_session_t session, before;
    club_request_t request = sentinel_request();
    memset(&session, 0x11, sizeof session);
    session.token_state = VIVA_TOKEN_NONE;
    before = session;
    if (vivafx_build_in(&session, wanted, cap, &request)) return false;
    return request_untouched(&request) && memcmp(&session, &before, sizeof session) == 0;
}

static bool refused(uint16_t operation, const viva_arg_t *arg) {
    club_net_wanted_t wanted = vivafx_wanted(operation, arg);
    return refused_wanted(&wanted, VIVAFX_SCRATCH_BYTES);
}

static bool refused_with(const char *key, const char *value, uint16_t operation) {
    viva_arg_t arg = sales_arg(VIVAFX_WINTER_FROM, VIVAFX_WINTER_TO);
    bool result;
    vivafx_config_default();
    vivafx_config_set("VIVA_ACCOUNT_CLIENT_ID", vivafx_client);
    vivafx_config_set("VIVA_ACCOUNT_CLIENT_SECRET", vivafx_secret);
    vivafx_config_set(key, value);
    arg.page = 1;
    result = refused(operation, &arg);
    vivafx_config_default();
    return result;
}

static void t_null_arguments_are_refused(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = sales_arg(VIVAFX_WINTER_FROM, VIVAFX_WINTER_TO);
    club_net_wanted_t wanted = vivafx_wanted(VIVA_OP_WALLETS, &arg);
    club_config_t config = vivafx_config();
    club_config_t no_lookup = {NULL, NULL};
    club_slices_t slices = {NULL, NULL};
    club_request_t request = sentinel_request();
    static char storage[256];
    core_buf_t scratch;
    memset(&session, 0, sizeof session);
    CHECK(t, core_buf_init(&scratch, storage, sizeof storage));
    CHECK(t, !viva_build(NULL, &config, &slices, &wanted, &scratch, &request));
    CHECK(t, !viva_build(&session, NULL, &slices, &wanted, &scratch, &request));
    CHECK(t, !viva_build(&session, &no_lookup, &slices, &wanted, &scratch, &request));
    CHECK(t, !viva_build(&session, &config, NULL, &wanted, &scratch, &request));
    CHECK(t, !viva_build(&session, &config, &slices, NULL, &scratch, &request));
    CHECK(t, !viva_build(&session, &config, &slices, &wanted, NULL, &request));
    CHECK(t, !viva_build(&session, &config, &slices, &wanted, &scratch, NULL));
    CHECK(t, request_untouched(&request));
    CHECK(t, viva_build(&session, &config, &slices, &wanted, &scratch, &request));
}

static void t_another_adapter_an_unknown_op_or_no_clock_is_refused(ctest_t *t) {
    viva_arg_t arg = sales_arg(VIVAFX_WINTER_FROM, VIVAFX_WINTER_TO);
    club_net_wanted_t wanted = vivafx_wanted(VIVA_OP_SALES, &arg);
    vivafx_config_default();
    wanted.adapter = CLUB_ADAPTER_ICASH;
    CHECK(t, refused_wanted(&wanted, VIVAFX_SCRATCH_BYTES));
    CHECK(t, refused(VIVA_OP_NONE, &arg));
    CHECK(t, refused(VIVA_OP_ACCOUNT_TXNS + 1, &arg));
    arg.now_utc = 0;
    CHECK(t, refused(VIVA_OP_WALLETS, &arg));
    arg.now_utc = -60;
    CHECK(t, refused(VIVA_OP_WALLETS, &arg));
}

static void t_a_missing_or_invalid_merchant_id_causes_no_call(ctest_t *t) {
    CHECK(t, refused_with("VIVA_MERCHANT_ID", NULL, VIVA_OP_SALES));
    CHECK(t, refused_with("VIVA_MERCHANT_ID", "", VIVA_OP_WALLETS));
    CHECK(t, refused_with("VIVA_MERCHANT_ID", "with:colon", VIVA_OP_BENEFICIARIES));
    CHECK(t, refused_with("VIVA_MERCHANT_ID", "with space", VIVA_OP_WALLETS));
    CHECK(t, refused_with("VIVA_MERCHANT_ID", "tab\there", VIVA_OP_WALLETS));
    CHECK(t, refused_with("VIVA_MERCHANT_ID", "m-\xD0\x96", VIVA_OP_WALLETS));
    CHECK(t, refused_with("VIVA_MERCHANT_ID", "0123456789012345678901234567890123456789012345678901234567890123x",
                          VIVA_OP_WALLETS));
    CHECK(t, !refused_with("VIVA_MERCHANT_ID", "0123456789012345678901234567890123456789012345678901234567890123",
                           VIVA_OP_WALLETS));
    CHECK(t, refused_with("VIVA_MERCHANT_ID", NULL, VIVA_OP_ACCOUNT_TXNS));
}

static void t_a_missing_or_invalid_api_key_causes_no_call(ctest_t *t) {
    char long_key[130];
    memset(long_key, 'k', 129);
    long_key[129] = '\0';
    CHECK(t, refused_with("VIVA_API_KEY", NULL, VIVA_OP_SALES));
    CHECK(t, refused_with("VIVA_API_KEY", "", VIVA_OP_WALLETS));
    CHECK(t, refused_with("VIVA_API_KEY", "with space", VIVA_OP_WALLETS));
    CHECK(t, refused_with("VIVA_API_KEY", long_key, VIVA_OP_WALLETS));
    long_key[128] = '\0';
    CHECK(t, !refused_with("VIVA_API_KEY", long_key, VIVA_OP_WALLETS));
    CHECK(t, !refused_with("VIVA_API_KEY", "key:with:colons", VIVA_OP_WALLETS));
}

static void t_an_invalid_terminal_list_or_start_date_causes_no_call(ctest_t *t) {
    CHECK(t, refused_with("VIVA_TILL_TERMINALS", "1, 2", VIVA_OP_SALES));
    CHECK(t, refused_with("VIVA_TILL_TERMINALS", "7,7", VIVA_OP_WALLETS));
    CHECK(t, refused_with("VIVA_SALES_FROM", "2026-11-31", VIVA_OP_SALES));
    CHECK(t, refused_with("VIVA_SALES_FROM", "yesterday", VIVA_OP_BENEFICIARIES));
    CHECK(t, !refused_with("VIVA_TILL_TERMINALS", "7,8", VIVA_OP_SALES));
    CHECK(t, !refused_with("VIVA_SALES_FROM", "2026-11-01", VIVA_OP_SALES));
}

static void t_absent_account_keys_switch_the_search_off(ctest_t *t) {
    char long_secret[130];
    memset(long_secret, 's', 129);
    long_secret[129] = '\0';
    CHECK(t, refused_with("VIVA_ACCOUNT_CLIENT_ID", NULL, VIVA_OP_ACCOUNT_TXNS));
    CHECK(t, refused_with("VIVA_ACCOUNT_CLIENT_SECRET", NULL, VIVA_OP_ACCOUNT_TXNS));
    CHECK(t, refused_with("VIVA_ACCOUNT_CLIENT_ID", "with:colon", VIVA_OP_ACCOUNT_TXNS));
    CHECK(t, refused_with("VIVA_ACCOUNT_CLIENT_SECRET", long_secret, VIVA_OP_ACCOUNT_TXNS));
    CHECK(t, !refused_with("VIVA_ACCOUNT_CLIENT_ID", NULL, VIVA_OP_WALLETS));
    CHECK(t, !refused_with("VIVA_ACCOUNT_CLIENT_SECRET", NULL, VIVA_OP_SALES));
    CHECK(t, !refused_with("VIVA_TILL_TERMINALS", "7", VIVA_OP_ACCOUNT_TXNS));
}

static void t_sales_windows_must_be_forward_and_at_most_seventy_two_hours(ctest_t *t) {
    viva_arg_t arg;
    vivafx_config_default();
    arg = sales_arg(VIVAFX_WINTER_FROM, VIVAFX_WINTER_FROM);
    CHECK(t, refused(VIVA_OP_SALES, &arg));
    arg = sales_arg(VIVAFX_WINTER_FROM, VIVAFX_WINTER_FROM - 1);
    CHECK(t, refused(VIVA_OP_SALES, &arg));
    arg = sales_arg(VIVAFX_WINTER_FROM, VIVAFX_WINTER_FROM + VIVA_WINDOW_LIMIT_S + 1);
    CHECK(t, refused(VIVA_OP_SALES, &arg));
    arg = sales_arg(-1, VIVAFX_WINTER_FROM);
    CHECK(t, refused(VIVA_OP_SALES, &arg));
    arg = sales_arg(VIVAFX_WINTER_FROM, VIVAFX_WINTER_FROM + VIVA_WINDOW_LIMIT_S);
    CHECK(t, !refused(VIVA_OP_SALES, &arg));
}

static void t_a_search_page_zero_is_refused(ctest_t *t) {
    viva_arg_t arg = sales_arg(VIVAFX_WINTER_FROM, 0);
    CHECK(t, !refused_with("VIVA_TILL_TERMINALS", NULL, VIVA_OP_ACCOUNT_TXNS));
    vivafx_config_set("VIVA_ACCOUNT_CLIENT_ID", vivafx_client);
    vivafx_config_set("VIVA_ACCOUNT_CLIENT_SECRET", vivafx_secret);
    CHECK(t, refused(VIVA_OP_ACCOUNT_TXNS, &arg));
}

static void t_a_request_that_does_not_fit_the_scratch_is_refused(ctest_t *t) {
    viva_arg_t arg = sales_arg(VIVAFX_WINTER_FROM, VIVAFX_WINTER_TO);
    club_net_wanted_t wanted = vivafx_wanted(VIVA_OP_SALES, &arg);
    static viva_session_t session;
    club_request_t request;
    vivafx_config_default();
    CHECK(t, refused_wanted(&wanted, 120));
    CHECK(t, refused_wanted(&wanted, 0));
    memset(&session, 0, sizeof session);
    CHECK(t, vivafx_build_in(&session, &wanted, 160, &request));
}

static void t_no_key_and_no_secret_enters_the_session(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = sales_arg(VIVAFX_WINTER_FROM, VIVAFX_WINTER_TO);
    club_request_t request;
    memset(&session, 0, sizeof session);
    vivafx_config_default();
    vivafx_config_set("VIVA_ACCOUNT_CLIENT_ID", vivafx_client);
    vivafx_config_set("VIVA_ACCOUNT_CLIENT_SECRET", vivafx_secret);
    CHECK(t, vivafx_build(&session, VIVA_OP_SALES, &arg, &request));
    CHECK(t, vivafx_build(&session, VIVA_OP_WALLETS, &arg, &request));
    arg.page = 1;
    CHECK(t, vivafx_build(&session, VIVA_OP_ACCOUNT_TXNS, &arg, &request));
    CHECK(t, !vivafx_session_has(&session, vivafx_merchant));
    CHECK(t, !vivafx_session_has(&session, vivafx_api_key));
    CHECK(t, !vivafx_session_has(&session, vivafx_client));
    CHECK(t, !vivafx_session_has(&session, vivafx_secret));
    CHECK(t, !vivafx_session_has(&session, "ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ"));
}

CTEST_SUITE("vivawire_refuse", {"null_arguments_are_refused", t_null_arguments_are_refused},
            {"another_adapter_an_unknown_op_or_no_clock_is_refused",
             t_another_adapter_an_unknown_op_or_no_clock_is_refused},
            {"a_missing_or_invalid_merchant_id_causes_no_call", t_a_missing_or_invalid_merchant_id_causes_no_call},
            {"a_missing_or_invalid_api_key_causes_no_call", t_a_missing_or_invalid_api_key_causes_no_call},
            {"an_invalid_terminal_list_or_start_date_causes_no_call",
             t_an_invalid_terminal_list_or_start_date_causes_no_call},
            {"absent_account_keys_switch_the_search_off", t_absent_account_keys_switch_the_search_off},
            {"sales_windows_must_be_forward_and_at_most_seventy_two_hours",
             t_sales_windows_must_be_forward_and_at_most_seventy_two_hours},
            {"a_search_page_zero_is_refused", t_a_search_page_zero_is_refused},
            {"a_request_that_does_not_fit_the_scratch_is_refused", t_a_request_that_does_not_fit_the_scratch_is_refused},
            {"no_key_and_no_secret_enters_the_session", t_no_key_and_no_secret_enters_the_session})
