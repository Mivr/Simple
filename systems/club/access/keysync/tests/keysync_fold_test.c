#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/access/keysync/tests/ksfx.h"

static keysync_slice_t g_s;

static void fold_asked(void) {
    keysync_asked_t asked = {KEYSYNC_REASON_MANUAL, {0}};
    ev_t e = ksfx_event(KEYSYNC_ASKED, &asked, sizeof asked);
    keysync_fold(&g_s, &e);
}

static void fold_started(uint32_t call, uint8_t reason, int64_t started_utc) {
    keysync_started_t started;
    ev_t e;
    memset(&started, 0, sizeof started);
    started.call = call;
    started.reason = reason;
    started.started_utc = started_utc;
    e = ksfx_event(KEYSYNC_STARTED, &started, sizeof started);
    keysync_fold(&g_s, &e);
}

static keysync_ended_t ended_of(uint32_t call, uint8_t outcome, int64_t ended_utc) {
    keysync_ended_t ended;
    memset(&ended, 0, sizeof ended);
    ended.call = call;
    ended.outcome = outcome;
    ended.n_keys = 2;
    ended.n_skipped = 1;
    ended.n_dropped = 3;
    ended.http_status = outcome == CLUB_NET_OK ? 200 : 429;
    ended.retry_after_s = 120;
    ended.ended_utc = ended_utc;
    return ended;
}

static void fold_ended(const keysync_ended_t *ended) {
    ev_t e = ksfx_event(KEYSYNC_ENDED, ended, sizeof *ended);
    keysync_fold(&g_s, &e);
}

static void t_asked_sets_asked(ctest_t *t) {
    memset(&g_s, 0, sizeof g_s);
    fold_asked();
    CHECK_EQ_U64(t, g_s.asked, 1);
    fold_asked();
    CHECK_EQ_U64(t, g_s.asked, 1);
}

static void t_started_records_the_call_and_clears_asked(ctest_t *t) {
    memset(&g_s, 0, sizeof g_s);
    g_s.asked = 1;
    fold_started(5, KEYSYNC_REASON_MANUAL, KSFX_T0);
    CHECK_EQ_U64(t, g_s.last_call, 5);
    CHECK_EQ_U64(t, g_s.in_flight, 5);
    CHECK_EQ_U64(t, g_s.reason, KEYSYNC_REASON_MANUAL);
    CHECK_EQ_I64(t, g_s.started_utc, KSFX_T0);
    CHECK_EQ_U64(t, g_s.asked, 0);
}

static void t_ended_ok_records_the_success(ctest_t *t) {
    keysync_ended_t ended = ended_of(1, CLUB_NET_OK, KSFX_T0 + 2);
    memset(&g_s, 0, sizeof g_s);
    g_s.failures = 3;
    fold_started(1, KEYSYNC_REASON_SCHEDULE, KSFX_T0);
    fold_ended(&ended);
    CHECK_EQ_U64(t, g_s.in_flight, 0);
    CHECK_EQ_U64(t, g_s.fetches, 1);
    CHECK_EQ_U64(t, g_s.failed_fetches, 0);
    CHECK_EQ_I64(t, g_s.last_ok_utc, KSFX_T0 + 2);
    CHECK_EQ_I64(t, g_s.last_failure_utc, 0);
    CHECK_EQ_U64(t, g_s.failures, 0);
    CHECK_EQ_U64(t, g_s.n_keys, 2);
    CHECK_EQ_U64(t, g_s.n_skipped, 1);
    CHECK_EQ_U64(t, g_s.last_http_status, 0);
    CHECK_EQ_U64(t, g_s.retry_after_s, 0);
}

static void t_ended_failure_records_the_failure(ctest_t *t) {
    keysync_ended_t ended = ended_of(1, CLUB_NET_LIMITED, KSFX_T0 + 3);
    memset(&g_s, 0, sizeof g_s);
    fold_started(1, KEYSYNC_REASON_SCHEDULE, KSFX_T0);
    fold_ended(&ended);
    CHECK_EQ_U64(t, g_s.in_flight, 0);
    CHECK_EQ_U64(t, g_s.fetches, 1);
    CHECK_EQ_U64(t, g_s.failed_fetches, 1);
    CHECK_EQ_I64(t, g_s.last_failure_utc, KSFX_T0 + 3);
    CHECK_EQ_I64(t, g_s.last_ok_utc, 0);
    CHECK_EQ_U64(t, g_s.last_outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(t, g_s.last_http_status, 429);
    CHECK_EQ_U64(t, g_s.retry_after_s, 120);
    CHECK_EQ_U64(t, g_s.failures, 1);
    CHECK_EQ_U64(t, g_s.n_keys, 0);
}

static void t_ended_without_a_time_takes_the_start_time(ctest_t *t) {
    keysync_ended_t ok = ended_of(1, CLUB_NET_OK, 0);
    keysync_ended_t failed = ended_of(2, CLUB_NET_TIMEOUT, 0);
    memset(&g_s, 0, sizeof g_s);
    fold_started(1, KEYSYNC_REASON_SCHEDULE, KSFX_T0);
    fold_ended(&ok);
    CHECK_EQ_I64(t, g_s.last_ok_utc, KSFX_T0);
    fold_started(2, KEYSYNC_REASON_SCHEDULE, KSFX_T0 + 7);
    fold_ended(&failed);
    CHECK_EQ_I64(t, g_s.last_failure_utc, KSFX_T0 + 7);
}

static void t_ended_for_another_call_is_ignored(ctest_t *t) {
    keysync_ended_t other = ended_of(4, CLUB_NET_OK, KSFX_T0 + 1);
    keysync_ended_t idle = ended_of(0, CLUB_NET_OK, KSFX_T0 + 1);
    keysync_slice_t before;
    memset(&g_s, 0, sizeof g_s);
    fold_started(3, KEYSYNC_REASON_SCHEDULE, KSFX_T0);
    before = g_s;
    fold_ended(&other);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &before, sizeof before);
    memset(&g_s, 0, sizeof g_s);
    fold_ended(&idle);
    CHECK_EQ_U64(t, g_s.fetches, 0);
    CHECK_EQ_I64(t, g_s.last_ok_utc, 0);
}

static void t_failures_saturate_at_255(ctest_t *t) {
    memset(&g_s, 0, sizeof g_s);
    g_s.failures = 254;
    for (uint32_t call = 1; call <= 3; call++) {
        keysync_ended_t ended = ended_of(call, CLUB_NET_UNREACHABLE, KSFX_T0 + call);
        fold_started(call, KEYSYNC_REASON_SCHEDULE, KSFX_T0 + call);
        fold_ended(&ended);
    }
    CHECK_EQ_U64(t, g_s.failures, 255);
    CHECK_EQ_U64(t, g_s.failed_fetches, 3);
}

static void t_fetch_counters_wrap_at_two_to_the_32(ctest_t *t) {
    keysync_ended_t ended = ended_of(1, CLUB_NET_REFUSED, KSFX_T0);
    memset(&g_s, 0, sizeof g_s);
    g_s.fetches = UINT32_MAX;
    g_s.failed_fetches = UINT32_MAX;
    fold_started(1, KEYSYNC_REASON_SCHEDULE, KSFX_T0);
    fold_ended(&ended);
    CHECK_EQ_U64(t, g_s.fetches, 0);
    CHECK_EQ_U64(t, g_s.failed_fetches, 0);
}

static void t_other_types_and_versions_change_nothing(ctest_t *t) {
    keysync_slice_t zero;
    ev_t tick = ksfx_tick(KSFX_T0);
    ev_t asked_v2;
    memset(&g_s, 0, sizeof g_s);
    memset(&zero, 0, sizeof zero);
    keysync_fold(&g_s, &tick);
    memset(&asked_v2, 0, sizeof asked_v2);
    asked_v2.h.type = KEYSYNC_ASKED;
    asked_v2.h.ver = KEYSYNC_TYPE_VERSION + 1;
    keysync_fold(&g_s, &asked_v2);
    keysync_fold(NULL, &tick);
    keysync_fold(&g_s, NULL);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &zero, sizeof zero);
}

CTEST_SUITE("keysync_fold", {"asked_sets_asked", t_asked_sets_asked},
            {"started_records_the_call_and_clears_asked", t_started_records_the_call_and_clears_asked},
            {"ended_ok_records_the_success", t_ended_ok_records_the_success},
            {"ended_failure_records_the_failure", t_ended_failure_records_the_failure},
            {"ended_without_a_time_takes_the_start_time", t_ended_without_a_time_takes_the_start_time},
            {"ended_for_another_call_is_ignored", t_ended_for_another_call_is_ignored},
            {"failures_saturate_at_255", t_failures_saturate_at_255},
            {"fetch_counters_wrap_at_two_to_the_32", t_fetch_counters_wrap_at_two_to_the_32},
            {"other_types_and_versions_change_nothing", t_other_types_and_versions_change_nothing})
