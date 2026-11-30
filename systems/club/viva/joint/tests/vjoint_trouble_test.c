#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/joint/tests/vjoint.h"

enum {
    RETRY_AFTER_S = 120,
    QUARTER = 15 * VJ_MINUTE,
    ACCOUNT_SPAN = 13 * VJ_HOUR,
    ACCOUNT_TRIES = 3,
    UNCONFIGURED_SPAN = 25 * VJ_HOUR,
    UNCONFIGURED_TRIES = 100
};

static bool opened(void) {
    if (!vj_open()) return false;
    vj_seed_week();
    vj_seed_wallets();
    vj_seed_payees();
    return true;
}

static bool call_is(size_t index, int64_t at_utc, uint8_t outcome) {
    const vj_call_t *call = vj_call(index);
    return call != NULL && call->built && call->at_utc == at_utc && call->outcome == outcome;
}

static vj_path_t path_of(const char *method, const char *host, const char *path, const char *body) {
    club_request_t request;
    memset(&request, 0, sizeof request);
    request.method = core_str_from_cstr(method);
    request.host = core_str_from_cstr(host);
    request.path = core_str_from_cstr(path);
    request.body = core_str_from_cstr(body);
    return vj_path_of(&request);
}

static void t_the_guard_admits_only_the_three_reading_gets(ctest_t *test) {
    static const char search[] = "/dataservices/v2/accounttransactions/Search?PageSize=500&Page=1";
    static const char window[] = "/api/transactions?dateFrom=2026-12-03T12:00:00&dateTo=2026-12-04T12:00:00";
    CHECK_EQ_U64(test, path_of("POST", viva_host_accounts, "/connect/token", "grant_type=client_credentials"),
                 VJ_PATH_OTHER);
    CHECK_EQ_U64(test, path_of("POST", viva_host_api, search, "{}"), VJ_PATH_OTHER);
    CHECK_EQ_U64(test, path_of("DELETE", viva_host_classic, "/api/transactions/5e1a0000", ""), VJ_PATH_OTHER);
    CHECK_EQ_U64(test, path_of("POST", viva_host_classic, "/api/wallets", ""), VJ_PATH_OTHER);
    CHECK_EQ_U64(test, path_of("GET", viva_host_classic, "/api/bankaccounts", "{}"), VJ_PATH_OTHER);
    CHECK_EQ_U64(test, path_of("GET", viva_host_api, "/api/wallets", ""), VJ_PATH_OTHER);
    CHECK_EQ_U64(test, path_of("GET", viva_host_classic, "/api/wallets", ""), VJ_PATH_WALLETS);
    CHECK_EQ_U64(test, path_of("GET", viva_host_classic, "/api/bankaccounts", ""), VJ_PATH_PAYEES);
    CHECK_EQ_U64(test, path_of("GET", viva_host_classic, window, ""), VJ_PATH_SALES);
}

static void t_a_rate_limit_waits_its_retry_after(ctest_t *test) {
    CHECK(test, opened());
    vj_fault(VJ_FAULT_LIMITED, 1, RETRY_AFTER_S);
    (void)vj_ticks(VJ_NOW, VJ_NOW + RETRY_AFTER_S);
    CHECK_EQ_U64(test, vj_n_calls(), 1);
    CHECK(test, call_is(0, VJ_NOW, CLUB_NET_LIMITED));
    CHECK_EQ_U64(test, vj_call(0)->http_status, VJ_HTTP_LIMITED);
    CHECK_EQ_I64(test, vj_sync()->retry_at_utc, VJ_NOW + RETRY_AFTER_S);
    (void)vj_ticks(VJ_NOW + RETRY_AFTER_S, VJ_NOW + RETRY_AFTER_S + VJ_STEP);
    CHECK(test, call_is(1, VJ_NOW + RETRY_AFTER_S, CLUB_NET_OK));
    CHECK_EQ_U64(test, vj_call(1)->path, VJ_PATH_WALLETS);
    CHECK_EQ_U64(test, vj_sync()->limited_streak, 0);
    CHECK(test, vj_quiet());
}

static void t_a_rate_limit_without_retry_after_doubles_its_wait(ctest_t *test) {
    int64_t second = VJ_NOW + VIVA_LIMITED_BASE_S;
    int64_t third = second + 2 * VIVA_LIMITED_BASE_S;
    CHECK(test, opened());
    vj_fault(VJ_FAULT_LIMITED, 2, 0);
    (void)vj_ticks(VJ_NOW, third + VJ_STEP);
    CHECK(test, call_is(0, VJ_NOW, CLUB_NET_LIMITED));
    CHECK(test, call_is(1, second, CLUB_NET_LIMITED));
    CHECK(test, call_is(2, third, CLUB_NET_OK));
    CHECK_EQ_U64(test, vj_n_calls(), 3);
    CHECK(test, vj_quiet());
}

static void t_success_false_is_refused_and_backs_off(ctest_t *test) {
    int64_t third = VJ_NOW + 3 * VIVA_RETRY_BASE_S;
    int64_t recovered = third + 4 * VIVA_RETRY_BASE_S;
    CHECK(test, opened());
    vj_fault(VJ_FAULT_API_ERROR, 3, 0);
    (void)vj_ticks(VJ_NOW, third + VJ_STEP);
    CHECK(test, call_is(0, VJ_NOW, CLUB_NET_REFUSED));
    CHECK(test, call_is(1, VJ_NOW + VIVA_RETRY_BASE_S, CLUB_NET_REFUSED));
    CHECK(test, call_is(2, third, CLUB_NET_REFUSED));
    CHECK_EQ_U64(test, vj_stats.last_ended.done.answer, VIVA_ANSWER_API_ERROR);
    CHECK_EQ_U64(test, vj_stats.last_ended.done.error_code, VJ_REFUSAL_CODE);
    CHECK_EQ_U64(test, vj_stats.last_ended.note, VIVA_NOTE_NONE);
    CHECK_EQ_U64(test, vj_sync()->fail_streak, 3);
    CHECK_EQ_U64(test, vj_sync()->last_outcome, CLUB_NET_REFUSED);
    CHECK_EQ_I64(test, vj_sync()->retry_at_utc, recovered);
    (void)vj_ticks(third + VJ_STEP, recovered + VJ_STEP);
    CHECK(test, call_is(3, recovered, CLUB_NET_OK));
    CHECK_EQ_U64(test, vj_sync()->fail_streak, 0);
    CHECK_EQ_I64(test, vj_sync()->failing_since_utc, 0);
    CHECK(test, vj_quiet());
}

static bool notified_since(int64_t since) {
    const notify_record_t *record = notify_get(vj_notify(), 1);
    uint8_t subject[CLUB_ID_BYTES];
    viva_failing_subject(since, subject);
    return record != NULL && record->kind == NOTIFY_KIND_ADAPTER_FAILING &&
           memcmp(record->subject, subject, CLUB_ID_BYTES) == 0 && record->raised_utc >= since + VIVA_FAILING_S &&
           record->raised_utc <= since + VIVA_FAILING_S + QUARTER;
}

static void t_a_day_down_notifies_once(ctest_t *test) {
    int64_t since;
    CHECK(test, opened());
    (void)vj_ticks(VJ_NOW, VJ_NOW + 2 * VJ_MINUTE);
    vj_fault(VJ_FAULT_DOWN, VJ_FOREVER, 0);
    (void)vj_ticks(VJ_NOW + 2 * VJ_MINUTE, VJ_NOW + 2 * QUARTER);
    since = vj_sync()->failing_since_utc;
    CHECK(test, since > VJ_NOW);
    CHECK_EQ_U64(test, vj_last_exchange(VJ_PATH_WALLETS)->http_status, VJ_HTTP_UNAVAILABLE);
    CHECK_EQ_U64(test, vj_sync()->last_outcome, CLUB_NET_BAD_ANSWER);
    (void)vj_ticks(VJ_NOW + 2 * QUARTER, since + VIVA_FAILING_S - VJ_STEP);
    CHECK_EQ_U64(test, notify_count(vj_notify()), 0);
    (void)vj_ticks(since + VIVA_FAILING_S - VJ_STEP, since + VIVA_FAILING_S + 6 * VJ_HOUR);
    CHECK_EQ_U64(test, notify_count(vj_notify()), 1);
    CHECK_EQ_U64(test, vj_stats.opened, 1);
    CHECK(test, notified_since(since));
    vj_fault(VJ_FAULT_NONE, 0, 0);
    (void)vj_ticks(since + VIVA_FAILING_S + 6 * VJ_HOUR, since + VIVA_FAILING_S + 6 * VJ_HOUR + 2 * QUARTER);
    CHECK_EQ_I64(test, vj_sync()->failing_since_utc, 0);
    CHECK_EQ_U64(test, notify_count(vj_notify()), 1);
    CHECK(test, vj_quiet());
}

static void t_account_transactions_stay_off_without_their_keys(ctest_t *test) {
    size_t served = 0;
    CHECK(test, opened());
    CHECK_EQ_U64(test, vj_config_get(NULL, core_str_from_cstr("VIVA_ACCOUNT_CLIENT_ID")).len, 0);
    CHECK_EQ_U64(test, vj_config_get(NULL, core_str_from_cstr("VIVA_ACCOUNT_CLIENT_SECRET")).len, 0);
    (void)vj_ticks(VJ_NOW, VJ_NOW + ACCOUNT_SPAN);
    CHECK_EQ_U64(test, vj_refused_between(VIVA_OP_ACCOUNT_TXNS, VJ_NOW, VJ_NOW + ACCOUNT_SPAN), ACCOUNT_TRIES);
    CHECK_EQ_U64(test, vj_sync()->account_off, 1);
    CHECK(test, vj_sync()->account_off_until_utc > VJ_NOW + ACCOUNT_SPAN - VJ_HOUR);
    CHECK_EQ_I64(test, vj_sync()->last_failure_utc, 0);
    for (size_t path = 0; path < VJ_PATH_COUNT; path++) served += vj_viva.served[path];
    CHECK_EQ_U64(test, served, vj_exchanges_between(VJ_PATH_OTHER, VJ_NOW, VJ_NOW + ACCOUNT_SPAN));
    vj_sync_now();
    (void)vj_ticks(VJ_NOW + ACCOUNT_SPAN, VJ_NOW + ACCOUNT_SPAN + VJ_MINUTE);
    CHECK_EQ_U64(test, vj_refused_between(VIVA_OP_ACCOUNT_TXNS, VJ_NOW + ACCOUNT_SPAN, VJ_NOW + ACCOUNT_SPAN + VJ_MINUTE),
                 1);
    CHECK_EQ_U64(test, vj_stats.opened, 0);
    CHECK(test, vj_quiet());
}

static void t_a_missing_key_makes_no_call_and_raises_nothing(ctest_t *test) {
    club_sync_status_t status;
    CHECK(test, opened());
    vj_config_set("VIVA_API_KEY", NULL);
    (void)vj_ticks(VJ_NOW, VJ_NOW + UNCONFIGURED_SPAN);
    CHECK_EQ_U64(test, vj_exchanges_between(VJ_PATH_OTHER, VJ_NOW, VJ_NOW + UNCONFIGURED_SPAN), 0);
    CHECK(test, vj_stats.refused_builds >= UNCONFIGURED_TRIES);
    CHECK_EQ_U64(test, vj_sync()->not_configured, 1);
    CHECK(test, viva_status(vj_sync(), &status));
    CHECK_EQ_U64(test, status.last_outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_U64(test, vj_stats.opened, 0);
    vj_config_set("VIVA_API_KEY", "joint-key-55");
    vj_sync_now();
    (void)vj_ticks(VJ_NOW + UNCONFIGURED_SPAN, VJ_NOW + UNCONFIGURED_SPAN + VJ_MINUTE);
    CHECK_EQ_U64(test, vj_exchanges_between(VJ_PATH_WALLETS, VJ_NOW + UNCONFIGURED_SPAN, VJ_NOW + UNCONFIGURED_SPAN + VJ_MINUTE),
                 1);
    CHECK_EQ_U64(test, vj_sync()->not_configured, 0);
    CHECK(test, vj_quiet());
}

CTEST_SUITE("vjoint_trouble",
            {"the_guard_admits_only_the_three_reading_gets", t_the_guard_admits_only_the_three_reading_gets},
            {"a_rate_limit_waits_its_retry_after", t_a_rate_limit_waits_its_retry_after},
            {"a_rate_limit_without_retry_after_doubles_its_wait", t_a_rate_limit_without_retry_after_doubles_its_wait},
            {"success_false_is_refused_and_backs_off", t_success_false_is_refused_and_backs_off},
            {"a_day_down_notifies_once", t_a_day_down_notifies_once},
            {"account_transactions_stay_off_without_their_keys", t_account_transactions_stay_off_without_their_keys},
            {"a_missing_key_makes_no_call_and_raises_nothing", t_a_missing_key_makes_no_call_and_raises_nothing})
